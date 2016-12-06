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
	"errors"
	"fmt"
	"math/rand"
	"time"

	"github.com/golang/glog"
	"golang.org/x/net/context"
	"google.golang.org/grpc"

	shufflerpb "cobalt"
	"storage"
)

var lastTime time.Time

// shuffle shuffles the list of ObservationInfos and returns a random ordering
// of Observations that are sent to the Analyzer.
func shuffle(obInfos []*storage.ObservationInfo) []*storage.ObservationInfo {
	numObservations := len(obInfos)

	// Get a random ordering for all messages. We assume that the random
	// number generator is appropriately seeded.
	perm := rand.Perm(numObservations)

	shuffledObservations := make([]*storage.ObservationInfo, numObservations)
	for i, rnd := range perm {
		shuffledObservations[i] = obInfos[rnd]
	}

	return shuffledObservations
}

// Dispatch function either routes the incoming request from Encoder to next
// Shuffler or to the Analyzer, if the dispatch criteria is met. If the
// dispatch criteria is not met, the incoming Observation is buffered locally
// for the next dispatch attempt.
func Dispatch(ch chan *shufflerpb.Envelope, config *shufflerpb.ShufflerConfig, store storage.Store) {
	envelope := <-ch // receive from channel

	// Check the recipient first. If the request is intended for another Shuffler
	// do not open the envelope and route it to the next Shuffler directly.
	recipientURL := config.GetGlobalConfig().AnalyzerUrl
	if envelope.RecipientUrl != "" {
		recipientURL = envelope.RecipientUrl
		// TODO: Route the packet to the next Shuffler.
	}

	// If the request is intended for an Analyzer, extract the Observation from
	// the sealed envelope, save the Observation locally and route it to the
	// Analyzer if the dispatch criteria is met.
	if err := store.AddObservation(*envelope.GetObservationMetaData(), storage.MakeObservationInfo(envelope.GetEncryptedMessage())); err != nil {
		glog.V(2).Infoln("Error in saving observation: %v", envelope.GetObservationMetaData())
		return
	}

	// Shuffler dispatches data to the Analyzer based on time and volume as
	// follows:
	// 1. The dispatch interval between attempts should be atleast
	//    |frequency_in_hours| as specified in the Shuffler configuration.
	// 2. If eligible, Shuffler sends |ObservationBatch| to the Analyzer for each
	//    |ObservationMetadata| key only if:
	//    - The batch contains atleast |threshold| number of Observations, and
	//    - For each eligible batch, the Observations in that batch will be
	//      dispatched to the Analyzer and deleted from the Shuffler, and
	//    - For each batch whose Observations are not dispatched to the Analyzer
	//      because the batch size is too small, the Shuffler will delete those
	//      Observations from the batch whose age is at least |disposal_age_days|
	//      specified in the configuration.
	if isEligibleForNextDispatch(config.GetGlobalConfig().FrequencyInHours) {
		// Send ObservationBatch per key separately
		for _, key := range store.GetKeys() {
			// Get list of Observations for each key
			obInfos, err := store.GetObservations(key)
			if err != nil {
				glog.V(2).Infoln("GetObservation call failed for key: %v with error: %v", key, err)
				return
			}

			// Check batch size.
			if uint32(len(obInfos)) >= config.GetGlobalConfig().Threshold {
				// Shuffle the current batch
				shuffle(obInfos)

				// Send the shuffled batch to Analyzer
				encryptedMessages := make([]*shufflerpb.EncryptedMessage, len(obInfos))
				for _, obInfo := range obInfos {
					encryptedMessages = append(encryptedMessages, (*obInfo).EncryptedMessage)
				}
				obBatch := &shufflerpb.ObservationBatch{
					MetaData:             &key,
					EncryptedObservation: encryptedMessages,
				}

				err = forwardToAnalyzer(obBatch, recipientURL)
				if err != nil {
					glog.V(2).Infoln("Error in transmitting data to Analyzer for key [%v]: %v", key, err)
					return
				}
			} else {
				// If threshold policy is not met, loop through the messages and check
				// if any messages are in the queue for more than the allowed duration
				// |dispage_age_days|. If found, discard them, otherwise queue it back
				// in the store for the next dispatch event.
				now := time.Now()
				disposalAgeInHours := config.GetGlobalConfig().DisposalAgeDays * 24
				filteredObInfos := obInfos[:0]
				for _, obInfo := range obInfos {
					if uint32(now.Sub(obInfo.CreationTimestamp).Hours()) < disposalAgeInHours {
						filteredObInfos = append(filteredObInfos, obInfo)
					}
				}
				if err = store.EraseAll(key); err != nil {
					glog.V(2).Infoln("Error in removing unfiltered observations: %v", key)
					return
				}
				for _, filteredObInfo := range filteredObInfos {
					if err = store.AddObservation(key, filteredObInfo); err != nil {
						glog.V(2).Infoln("Error in saving filtered observations: %v", key)
						return
					}
				}
			}
		}
	}
}

// isEligibleForNextDispatch determines if the Shuffler is eligible for sending
// requests to the Analyzer based on the |frequency_in_hours| configuration
// between dispatch intervals.
func isEligibleForNextDispatch(frequencyInHours uint32) bool {
	now := time.Now()
	if uint32(now.Sub(lastTime).Hours()) < frequencyInHours {
		return false
	}
	lastTime = now
	return true
}

// forwardToAnalyzer sends Observations for a given ObservationMetadata key to
// Analyzer using the AddObservations grpc call.
func forwardToAnalyzer(obBatch *shufflerpb.ObservationBatch, analyzerURL string) error {
	if analyzerURL == "" {
		return errors.New("Invalid analyzer url")
	}

	if obBatch == nil {
		return errors.New("Empty ObservationBatch")
	}

	glog.V(2).Infoln("Connecting to recipient:", analyzerURL)
	conn, err := grpc.Dial(analyzerURL, grpc.WithInsecure(), grpc.WithTimeout(time.Second*30))

	if err != nil {
		return fmt.Errorf("Connection failed for: %v with error: %v", analyzerURL, err)
	}

	defer conn.Close()
	c := shufflerpb.NewAnalyzerClient(conn)

	// Analyzer forwards a new context, so as to break the context correlation
	// between originating request and the shuffled request that is being
	// forwarded.
	_, err = c.AddObservations(context.Background(), obBatch)

	if err != nil {
		return fmt.Errorf("AddObservations call failed with error: %v", err)
	}

	glog.V(2).Infoln("Shuffler to Analyzer grpc call executed successfully")
	return nil
}
