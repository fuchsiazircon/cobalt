// Copyright 2016 The Fuchsia Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//    http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

// Shuffler receives ciphertexts from Encoders (end users), buffers them
// according to a policy, and then batch sends them in a random order to an
// Analyzer. The purpose is to break linkability between end users and
// ciphertexts from the Analyzer's point of view. The Analyzer does not know
// which end user produced which ciphertext.

package dispatcher

import (
	"fmt"
	"time"

	"github.com/golang/glog"
	"golang.org/x/net/context"
	"google.golang.org/grpc"
	"google.golang.org/grpc/codes"

	shufflerpb "cobalt"
	"storage"
)

// Analyzer where the observations get collected, analyzed and reported.
type Analyzer interface {
	send(obBatch *shufflerpb.ObservationBatch) error
}

// AnalyzerClient sends data to Analyzer specified by |URL| using Grpc
// transport.
type AnalyzerClient struct {
	URL string
}

// send sends Observations for a given ObservationMetadata key to
// Analyzer using the AddObservations grpc call.
func (a *AnalyzerClient) send(obBatch *shufflerpb.ObservationBatch) error {
	if a.URL == "" {
		return grpc.Errorf(codes.InvalidArgument, "Analyzer URL is not set.")
	}

	if obBatch == nil {
		return grpc.Errorf(codes.InvalidArgument, "ObservationBatch is not set.")
	}

	glog.V(3).Infoln("Connecting to recipient: %s", a.URL)
	conn, err := grpc.Dial(a.URL, grpc.WithInsecure(), grpc.WithTimeout(time.Second*30))

	if err != nil {
		return grpc.Errorf(codes.Internal, "Connection failed for: %v with error: %v", a.URL, err)
	}

	defer conn.Close()
	c := shufflerpb.NewAnalyzerClient(conn)

	// Analyzer forwards a new context, so as to break the context correlation
	// between originating request and the shuffled request that is being
	// forwarded.
	_, err = c.AddObservations(context.Background(), obBatch)

	if err != nil {
		return grpc.Errorf(codes.Internal, "AddObservations call failed with error: %v", err)
	}

	glog.V(3).Infoln("Shuffler to Analyzer grpc call executed successfully")
	return nil
}

// Dispatcher stores and forwards encoder requests to |analyzer|s based on the
// type of |store|, |config|, |batchSize| and the |lastDispatchTime|.
type Dispatcher struct {
	store            storage.Store
	config           *shufflerpb.ShufflerConfig
	batchSize        int
	analyzer         Analyzer
	lastDispatchTime *time.Time
}

var dispatcherSingleton *Dispatcher

// Run function either routes the incoming request from Encoder to next
// Shuffler or to the Analyzer, if the dispatch criteria is met. If the
// dispatch criteria is not met, the incoming Observation is buffered locally
// for the next dispatch attempt.
func Run(config *shufflerpb.ShufflerConfig, store storage.Store, batchSize int, analyzer Analyzer) {
	if store == nil {
		glog.Fatal("Invalid data store handle, exiting.")
	}

	if config == nil {
		glog.Fatal("Invalid server config, exiting.")
	}

	if analyzer == nil {
		glog.Fatal("Invalid Analyzer handle")
	}

	if batchSize == 0 {
		glog.Fatal("Invalid batch size")
	}

	if dispatcherSingleton != nil {
		glog.Fatal("Run() must not be invoked twice, exiting.")
	}

	// invoke dispatcher
	now := time.Now()
	dispatcherSingleton := &Dispatcher{
		store:            store,
		config:           config,
		batchSize:        batchSize,
		analyzer:         analyzer,
		lastDispatchTime: &now,
	}
	for {
		dispatcherSingleton.Run()
	}
}

// Run dispatches data to the Analyzer based on time and volume as follows:
// 1. The dispatch interval between attempts should be atleast
//    |frequency_in_hours| as specified in the Shuffler configuration.
// 2. If eligible, Shuffler sends |ObservationBatch| to the Analyzer for
//    each |ObservationMetadata| key only if:
//    - The batch contains atleast |threshold| number of Observations, and
//    - For each eligible batch, the Observations in that batch will be
//      dispatched to the Analyzer and deleted from the Shuffler, and
//    - For each batch whose Observations are not dispatched to the Analyzer
//      because the batch size is too small, the Shuffler will delete those
//      Observations from the batch whose age is at least
//      |disposal_age_days| specified in the configuration.
func (d *Dispatcher) Run() {
	if d.store == nil {
		panic("Store handle is nil.")
	}

	if d.config == nil {
		panic("Shuffler config is nil.")
	}

	now := time.Now()
	if waitTime := d.dispatchOrWait(&now); waitTime > 0 {
		glog.V(3).Infoln("Put dispatcher in wait mode for [%d]s", waitTime)
		time.Sleep(time.Duration(waitTime))
	}

	glog.V(3).Infoln("Start dispatching ...")
	keys, err := d.store.GetKeys()
	if err != nil {
		glog.Errorf("GetKeys() failed with error: %v", err)
		return
	}
	for _, key := range keys {
		// Fetch bucket size for each key
		bucketSize, err := d.store.GetNumObservations(key)
		glog.V(3).Infoln("Bucket size from store: [%d]", bucketSize)
		if err != nil {
			glog.Errorf("GetNumObservations() failed for key: %v with error: %v", key, err)
			return
		}

		// Compare bucket size to the configured limit.
		if uint32(bucketSize) >= d.config.GetGlobalConfig().Threshold {
			// Send the shuffled bucket to Analyzer in chunks. If the bucket is too
			// big, send it in multiple chunks of size |batchSize|.
			obVals, storeErr := d.store.GetObservations(key)
			glog.V(3).Infoln("Threshold met, processing further...")
			if storeErr != nil {
				glog.Errorf("GetObservations() failed for key: %v with error: %v", key, storeErr)
				return
			}

			batchID := 0
			for i := 0; i < bucketSize; i += d.batchSize {
				batchID++
				glog.V(3).Infoln("Sending observations to Analyzer in chunks, batch [%d] in progress...", batchID)
				batchToSend := getObservationBatchChunk(key, obVals, i, i+d.batchSize)
				sendErr := d.analyzer.send(batchToSend)
				if sendErr != nil {
					// TODO(ukode): Add retry behaviour for 3 or more attempts or use
					// exponential backoff for errors relating to network issues.
					glog.Errorf("Error in transmitting data to Analyzer for key [%v]: %v", key, sendErr)
					return
				}
			}

			// After successful send, remove the Observations from the local
			// datastore.
			if err = d.store.DeleteValues(key, obVals); err != nil {
				glog.Fatalf("Error in deleting dispatched observations from the store for key: %v", key)
			}
		} else {
			// If threshold policy is not met, loop through the messages and check
			// if any messages are in the queue for more than the allowed duration
			// |disposal_age_days|. If found, discard them, otherwise queue it back
			// in the store for the next dispatch event.
			err = d.updateObservations(key, storage.GetDayIndexUtc(time.Now()), d.config.GetGlobalConfig().DisposalAgeDays)
			if err != nil {
				glog.Errorf("Error in filtering Observations for key [%v]: %v", key, err)
				return
			}
		}
	}
}

// updateObservations deletes the observations for a given |key| from the store
// if the age of the observation is greater than the configured value
// |disposalAgeInDays|.
func (d *Dispatcher) updateObservations(key *shufflerpb.ObservationMetadata, currentDayIndex uint32, disposalAgeInDays uint32) error {
	if key == nil {
		panic("key is nil")
	}

	obVals, err := d.store.GetObservations(key)
	if err != nil {
		glog.Errorf("GetObservation call failed for key: %v with error: %v", key, err)
		return nil
	} else if len(obVals) == 0 {
		return nil // nothing to be updated
	}

	var staleObVals []*shufflerpb.ObservationVal
	for _, obVal := range obVals {
		if currentDayIndex-obVal.ArrivalDayIndex > disposalAgeInDays {
			staleObVals = append(staleObVals, obVal)
		}
	}

	if err := d.store.DeleteValues(key, staleObVals); err != nil {
		return fmt.Errorf("Error [%v] in deleting old observations for metadata: %v", err, key)
	}
	return nil
}

// dispatchOrWait returns |waitTimeInSecs| from the |currentTime| for the next
// dispatch event. If the Shuffler's dispatch interval is greater than the
// configured |frequency_in_hours| value, "0" is returned so dispatch happens
// immediately. Panics if dispatcher |d| is not set.
func (d *Dispatcher) dispatchOrWait(currentTime *time.Time) (waitTimeInSecs float64) {
	if d == nil {
		panic("Dispatcher is not set")
	}

	if d.lastDispatchTime == nil {
		panic("Dispatcher's lastDispatchTime is nil")
	}

	if d.config == nil {
		panic("Dispatcher's config is nil")
	}

	if currentTime == nil {
		panic("currentTime is nil")
	}

	frequencyInHours := d.config.GetGlobalConfig().FrequencyInHours
	diff := currentTime.Sub(*d.lastDispatchTime)
	if uint32(diff.Hours()) < frequencyInHours {
		waitTimeInSecs = diff.Seconds()
		return
	}

	// lastDispatchTime is updated both at system startup and the elapsed time
	// between the dispatch attempts is greater than |frequencyInHours|.
	d.lastDispatchTime = currentTime
	return
}

// getObservationBatchChunk returns the chunk of Observations starting from
// index |start| to index |end| from the given list.
func getObservationBatchChunk(key *shufflerpb.ObservationMetadata, obVals []*shufflerpb.ObservationVal, start int, end int) *shufflerpb.ObservationBatch {
	var encryptedMessages []*shufflerpb.EncryptedMessage
	for i := start; i < end && i < len(obVals); i++ {
		encryptedMessages = append(encryptedMessages, obVals[i].EncryptedObservation)
	}

	return &shufflerpb.ObservationBatch{
		MetaData:             key,
		EncryptedObservation: encryptedMessages,
	}
}
