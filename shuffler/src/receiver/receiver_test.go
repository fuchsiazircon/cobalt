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

package receiver

import (
	"context"
	"crypto/rand"
	"reflect"
	"testing"

	"github.com/golang/protobuf/proto"

	shufflerpb "cobalt"
	"storage"
	"util"
)

var testEnvelopes []*shufflerpb.Envelope

// generateEnvelope generates an Envelope containing |numBatches|
// ObservationBatches containing |numObservationsPerBatch| EncryptedMessages
// each containing random ciphertext bytes.
func generateEnvelope(numBatches int, numObservationsPerBatch int) *shufflerpb.Envelope {
	var bytes = make([]byte, 20)
	var batch []*shufflerpb.ObservationBatch
	for i := 1; i <= numBatches; i++ {
		var eMsgList []*shufflerpb.EncryptedMessage
		for j := 0; j < numObservationsPerBatch; j++ {
			rand.Read(bytes)
			eMsgList = append(eMsgList, &shufflerpb.EncryptedMessage{
				Ciphertext: bytes,
			})
		}

		batch = append(batch, &shufflerpb.ObservationBatch{
			MetaData: &shufflerpb.ObservationMetadata{
				CustomerId: uint32(i),
				ProjectId:  uint32(i),
				MetricId:   uint32(i),
				DayIndex:   uint32(i),
			},
			EncryptedObservation: eMsgList,
		})
	}

	return &shufflerpb.Envelope{Batch: batch}
}

// setTestEnvelopes initializes test envelopes for shuffler testing.
func setTestEnvelopes() {
	if testEnvelopes != nil {
		emptyEnvelope := &shufflerpb.Envelope{}
		envelopeWithOneObservation := generateEnvelope(1, 1)
		envelopeWithMultipleObservations := generateEnvelope(1, 7)
		envelopeWithHybridObservations := generateEnvelope(10, 5)
		testEnvelopes = []*shufflerpb.Envelope{emptyEnvelope, envelopeWithOneObservation, envelopeWithMultipleObservations, envelopeWithHybridObservations}
	}
}

func TestSetup(t *testing.T) {
	setTestEnvelopes()
}

func TestMemStoreShuffler(t *testing.T) {
	for _, envelope := range testEnvelopes {
		memStoreShuffler := &ShufflerServer{
			store: storage.NewMemStore(),
			config: ServerConfig{
				EnableTLS: false,
				CertFile:  "",
				KeyFile:   "",
				Port:      0,
			},
		}

		memStoreShuffler.doTestProcess(t, envelope)
	}
}

func TestLevelDBShuffler(t *testing.T) {
	for _, envelope := range testEnvelopes {
		levelDBStore, err := storage.NewLevelDBStore("/tmp")
		if err != nil {
			t.Errorf("Failed to initialize leveldb store")
			return
		}
		levelDBStoreShuffler := &ShufflerServer{
			store: levelDBStore,
			config: ServerConfig{
				EnableTLS: false,
				CertFile:  "",
				KeyFile:   "",
				Port:      0,
			},
		}

		levelDBStoreShuffler.doTestProcess(t, envelope)
	}
}

func (shuffler *ShufflerServer) doTestProcess(t *testing.T, envelope *shufflerpb.Envelope) {
	c := util.NoOpCrypter{}
	data, err := proto.Marshal(envelope)
	if err != nil {
		t.Fatalf("Error in marshalling envelope data: %v", err)
	}
	eMsg := &shufflerpb.EncryptedMessage{
		Ciphertext: c.Encrypt(data, "pubKeyHash"),
	}

	_, err = shuffler.Process(context.Background(), eMsg)
	if err != nil && !reflect.DeepEqual(envelope, shufflerpb.Envelope{}) {
		t.Fatalf("Expected success, got error: %v", err)
	}

	var om *shufflerpb.ObservationMetadata
	for _, batch := range envelope.GetBatch() {
		numObservations := len(batch.GetEncryptedObservation())
		if numObservations == 0 {
			continue
		}

		om = batch.GetMetaData()
		if obValSize, sErr := shuffler.store.GetNumObservations(om); sErr != nil {
			t.Errorf("got error %v, expected some saved observations", sErr)
		} else if obValSize != numObservations {
			t.Errorf("got observation count [%d], expected [%d] observations", obValSize, numObservations)
		}

		var gotObVals []*shufflerpb.ObservationVal
		if gotObVals, err = shuffler.store.GetObservations(om); err != nil {
			if numObservations != 0 {
				t.Errorf("got error %v, expected atleast one observation", err)
			}
		}

		// check the store if each observation was successfully saved
		for _, encryptedObservation := range batch.GetEncryptedObservation() {
			var found bool
			found = false
			for i := 0; i < numObservations; i++ {
				if reflect.DeepEqual(gotObVals[i].EncryptedObservation, encryptedObservation) {
					found = true
					break
				}
			}

			if !found {
				t.Errorf("Observation not saved by Shuffler [%v]", encryptedObservation)
			}
		}
	}

	// clear store contents before testing a new envelope
	storage.ResetStoreForTesting(shuffler.store, true)
}
