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

package dispatcher

import (
	"fmt"
	"math/rand"
	"reflect"
	"strconv"
	"strings"
	"testing"
	"time"

	shufflerpb "cobalt"
	"storage"
)

// createRandomObservationInfo constructs fake |ObservationInfo| for testing.
func createRandomObservationInfo(pubKey string) *storage.ObservationInfo {
	var bytes = make([]byte, 20)
	rand.Read(bytes)
	return &storage.ObservationInfo{
		CreationTimestamp: time.Now(),
		EncryptedMessage: &shufflerpb.EncryptedMessage{
			Scheme:     shufflerpb.EncryptedMessage_PK_SCHEME_1,
			PubKey:     pubKey,
			Ciphertext: bytes},
	}
}

// Create 10 ciphertexts (messages).
// Expect them to arrive at a different order from how they were inserted into
// the shuffler.
func TestShuffle(t *testing.T) {
	// Make test deterministic
	rand.Seed(1)

	num := 10

	// Create the input test ObservationInfos.
	testObInfos := make([][]*storage.ObservationInfo, 2)
	// empty list
	testObInfos[0] = make([]*storage.ObservationInfo, 0)
	testObInfos[0] = append(testObInfos[0], &storage.ObservationInfo{})
	// list with 10 items
	testObInfos[1] = make([]*storage.ObservationInfo, num)
	for i := 0; i < num; i++ {
		testObInfos[1] = append(testObInfos[1], createRandomObservationInfo(strings.Join([]string{"pubkey", strconv.Itoa(i)}, "-")))
	}

	fmt.Printf("Testing %v:", testObInfos[1][0])
	for _, testObInfo := range testObInfos {
		got := shuffle(testObInfo)

		// Check that basic shuffling occurred
		// TODO(bittau) define the acceptance criteria for how good a shuffle is
		// and assert them.
		fmt.Printf("Testing %v:", testObInfo)
		if reflect.DeepEqual(got, testObInfo) {
			if len(testObInfo) != 0 {
				t.Error("Error in shuffling Observations")
			}
		}
	}
}
