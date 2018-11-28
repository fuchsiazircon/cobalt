package config_parser

import (
	"config"
	"reflect"
	"testing"

	"github.com/golang/protobuf/proto"
)

func TestFilter(t *testing.T) {
	c := &config.MetricDefinition{
		MetaData: &config.MetricDefinition_Metadata{
			ExpirationDate: "A DATE!",
			Owner:          "Someone",
		},
	}
	expected := &config.MetricDefinition{
		MetaData: &config.MetricDefinition_Metadata{
			ExpirationDate: "",
			Owner:          "",
		},
	}

	if proto.Equal(c, expected) {
		t.Errorf("%v\n==\n%v", proto.MarshalTextString(&c), proto.MarshalTextString(&expected))
	}

	filterHideOnClient(reflect.ValueOf(c))

	if !proto.Equal(c, expected) {
		t.Errorf("%v\n!=\n%v", proto.MarshalTextString(&c), proto.MarshalTextString(&expected))
	}
}
