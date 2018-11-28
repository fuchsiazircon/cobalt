package config_parser

import (
	"config"
	"reflect"
	"strings"

	"github.com/golang/glog"
	"github.com/golang/protobuf/descriptor"
	"github.com/golang/protobuf/proto"
)

func FilterHideOnClient(c *config.CobaltConfig) {
	filterHideOnClient(reflect.ValueOf(c))
}

func filterHideOnClient(rc reflect.Value) {
	switch rc.Kind() {
	case reflect.Ptr:
		if rc.IsNil() {
			return
		}

		_, message := descriptor.ForMessage(rc.Interface().(descriptor.Message))
		for _, field := range message.GetField() {
			foundField := -1
			search := "name=" + field.GetName() + ","
			for i := 0; i < rc.Elem().NumField(); i++ {
				if strings.Contains(rc.Elem().Type().Field(i).Tag.Get("protobuf"), search) {
					foundField = i
					break
				}
			}

			// If we can't find field, it might not be set in the struct.
			if foundField < 0 {
				continue
			}

			options_extension, err := proto.GetExtension(field.GetOptions(), config.E_CobaltOptions)
			if err == nil {
				options, ok := options_extension.(*config.CobaltOptions)
				if ok && options.HideOnClient {
					rc.Elem().Field(foundField).Set(reflect.Zero(rc.Elem().Field(foundField).Type()))
					continue
				}
			}

			filterHideOnClient(rc.Elem().Field(foundField))
		}
	case reflect.Array, reflect.Slice:
		for i := 0; i < rc.Len(); i++ {
			filterHideOnClient(rc.Index(i))
		}
	case reflect.Map:
		for _, k := range rc.MapKeys() {
			filterHideOnClient(rc.MapIndex(k))
		}
	case reflect.Uint32, reflect.String, reflect.Int32:
		return
	default:
		glog.Exitf("Unexpected type found in protobuf: %v. If this is expected, add another value to the case in filter.go", rc.Kind())
	}
}
