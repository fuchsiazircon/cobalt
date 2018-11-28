package config_parser

import (
	"config"
	"fmt"
	"math/rand"
	"reflect"
	"strings"
	"testing"

	"github.com/golang/protobuf/proto"
)

const letterBytes = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"

func RandStringBytes(n int) string {
	b := make([]byte, n)
	for i := range b {
		b[i] = letterBytes[rand.Intn(len(letterBytes))]
	}
	return string(b)
}

func MakeRandom(ty reflect.Type) reflect.Value {
	objPtr := reflect.New(ty)
	obj := objPtr.Elem()

	switch obj.Kind() {
	case reflect.String:
		obj.SetString(RandStringBytes(rand.Intn(30)))
	case reflect.Struct:
		for i := 0; i < obj.NumField(); i++ {
			if obj.Type().Field(i).Tag.Get("protobuf_oneof") == "" && !strings.HasPrefix(obj.Type().Field(i).Name, "XXX_") {
				v := MakeRandom(obj.Field(i).Type())
				if v.Type() == obj.Field(i).Type() {
					obj.Field(i).Set(v)
				}
			} else {
				return objPtr
			}
		}
	case reflect.Array, reflect.Slice:
		numToAdd := rand.Intn(5)
		for i := 0; i < numToAdd; i++ {
			obj.Set(reflect.Append(obj, MakeRandom(obj.Type().Elem())))
		}
	case reflect.Uint,
		reflect.Uint8,
		reflect.Uint16,
		reflect.Uint32,
		reflect.Uint64:
		obj.SetUint(uint64(rand.Int63n(100)))
	case reflect.Int,
		reflect.Int8,
		reflect.Int16,
		reflect.Int32,
		reflect.Int64:
		obj.SetInt(rand.Int63n(100))
	case reflect.Float32, reflect.Float64:
		obj.SetFloat(rand.Float64())
	case reflect.Ptr:
		v := MakeRandom(obj.Type().Elem())
		if v.Kind() == reflect.Ptr {
			obj.Set(v)
		} else {
			obj.Set(v.Addr())
		}
	case reflect.Map:
		numToAdd := rand.Intn(5)
		obj.Set(reflect.MakeMap(obj.Type()))
		for i := 0; i < numToAdd; i++ {
			obj.SetMapIndex(MakeRandom(obj.Type().Key()), MakeRandom(obj.Type().Elem()))
		}
	default:
		fmt.Printf("Can't generate for: %v\n", obj.Kind())
		obj.Set(reflect.Zero(obj.Type()))
	}

	return obj
}

var filterTests = []struct {
	before proto.Message
	after  proto.Message
}{
	{
		before: &config.MetricDefinition{
			MetricName: "A Metric!",
			MetaData: &config.MetricDefinition_Metadata{
				ExpirationDate: "A DATE!",
				Owner:          []string{"Someone"},
			},
		},
		after: &config.MetricDefinition{
			MetricName: "A Metric!",
			MetaData:   &config.MetricDefinition_Metadata{},
		},
	},

	{
		before: &config.MetricDefinition{
			MetricName: "A Metric!",
			EventCodes: map[uint32]string{
				0: "An event code",
			},
		},
		after: &config.MetricDefinition{
			MetricName: "A Metric!",
		},
	},

	{
		before: &config.ReportDefinition{
			ReportName:    "A Report!",
			CandidateList: []string{"Candidate1", "Candidate2", "Candidate3"},
		},
		after: &config.ReportDefinition{
			ReportName: "A Report!",
		},
	},

	{
		before: &config.CobaltConfig{
			Customers: []*config.CustomerConfig{
				&config.CustomerConfig{
					Projects: []*config.ProjectConfig{
						&config.ProjectConfig{
							Metrics: []*config.MetricDefinition{
								&config.MetricDefinition{
									MetricName: "A Metric!",
									EventCodes: map[uint32]string{
										0: "An event code",
									},
								},
							},
						},
					},
				},
			},
		},
		after: &config.CobaltConfig{
			Customers: []*config.CustomerConfig{
				&config.CustomerConfig{
					Projects: []*config.ProjectConfig{
						&config.ProjectConfig{
							Metrics: []*config.MetricDefinition{
								&config.MetricDefinition{
									MetricName: "A Metric!",
								},
							},
						},
					},
				},
			},
		},
	},
}

func TestFilter(t *testing.T) {
	for _, tt := range filterTests {
		if proto.Equal(tt.before, tt.after) {
			t.Errorf("%v\n==\n%v", proto.MarshalTextString(tt.before), proto.MarshalTextString(tt.after))
		}

		filterReflectedValue(reflect.ValueOf(tt.before))

		if !proto.Equal(tt.before, tt.after) {
			t.Errorf("%v\n!=\n%v", proto.MarshalTextString(tt.before), proto.MarshalTextString(tt.after))
		}

		randObj := MakeRandom(reflect.TypeOf(tt.before))
		filterReflectedValue(randObj)
	}
}
