// Copyright 2017 The Fuchsia Authors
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

package storage

import (
	shufflerpb "cobalt"
	"reflect"
	"strconv"
	"strings"
	"testing"

	"github.com/golang/protobuf/proto"
)

// getTestMetadata constructs fake observation metadata for testing.
func getTestMetadata(customerID int, projectID int, metricID int, dayIndex int) *shufflerpb.ObservationMetadata {
	return &shufflerpb.ObservationMetadata{
		CustomerId: uint32(customerID),
		ProjectId:  uint32(projectID),
		MetricId:   uint32(metricID),
		DayIndex:   uint32(dayIndex),
	}
}

func verify(t *testing.T, pKey string) {
	index := strings.LastIndex(pKey, "_")
	part1 := pKey[0:index]
	part2 := pKey[index+1 : len(pKey)]
	if _, err := UnmarshalBKey(part1); err != nil {
		t.Errorf("got error [%v]", err)
	}

	if randID, err := strconv.Atoi(part2); err != nil {
		t.Errorf("got error [%v], want random id", err)
	} else if uint64(randID) < 0 {
		t.Errorf("Invalid rand id: %d", randID)
	}
}

func TestPKey(t *testing.T) {
	if _, err := PKey(nil); err == nil {
		t.Errorf("got no error, expected error for empty input")
	}

	key, _ := PKey(getTestMetadata(11, 12, 13, 14))
	verify(t, key)
}

func TestBKey(t *testing.T) {
	if s := BKey(nil); s != "" {
		t.Errorf("got [%v], want empty string", s)
	}

	om := getTestMetadata(1, 2, 3, 4)
	s := BKey(om)
	if s == "" {
		t.Errorf("got [%v], want [%v]", s, om)
	}

	got := &shufflerpb.ObservationMetadata{}
	if err := proto.UnmarshalText(s, got); err != nil {
		t.Errorf("got error [%v], want [%v]", err, om)
	} else if !reflect.DeepEqual(got, om) {
		t.Errorf("got [%v], want [%v]", got, om)
	}
}

func TestUnmarshalBKey(t *testing.T) {
	om := getTestMetadata(551, 12, 343, 890)
	s := BKey(om)

	if _, err := UnmarshalBKey(""); err == nil {
		t.Errorf("got no error, expected [invalid input] error")
	}
	if got, err := UnmarshalBKey(s); err != nil {
		t.Errorf("got error [%v], want unmarshalled proto", err)
	} else if !reflect.DeepEqual(om, got) {
		t.Errorf("got [%v], want [%v]", got, om)
	}
}

func TestExtractBKey(t *testing.T) {
	if r := ExtractBKey(""); r != "" {
		t.Errorf("got [%v], want empty string", r)
	}
	key, _ := PKey(getTestMetadata(11, 12, 13, 14))
	if _, err := UnmarshalBKey(ExtractBKey(key)); err != nil {
		t.Errorf("got [%v], want no error ", err)
	}
}
