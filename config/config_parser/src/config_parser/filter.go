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

		// Check if we can treat rc as a descriptor.Message
		message_interface, ok := rc.Interface().(descriptor.Message)

		if !ok {
			// This might be a oneof is* wrapper struct, so we should recurse down.
			for i := 0; i < rc.Elem().NumField(); i++ {
				filterHideOnClient(rc.Elem().Field(i))
			}
			return
		}

		// Loop through oneof fields since they are weird.
		for i := 0; i < rc.Elem().NumField(); i++ {
			if rc.Elem().Type().Field(i).Tag.Get("protobuf_oneof") != "" {
				filterHideOnClient(reflect.ValueOf(rc.Elem().Field(i).Interface()))
			}
		}

		// Get descriptor information
		_, message := descriptor.ForMessage(message_interface)
		for _, field := range message.GetField() {
			foundField := -1
			search := "name=" + field.GetName() + ","
			// Search through the struct for a matching field tag (there's no way to
			// convert field.GetName() to the generated field name, so we're stuck
			// with this See: https://github.com/golang/protobuf/issues/457)
			for i := 0; i < rc.Elem().NumField(); i++ {
				if strings.Contains(rc.Elem().Type().Field(i).Tag.Get("protobuf"), search) {
					foundField = i
					break
				}
			}

			// Oneof fields are not treated the same as other fields, so there will be
			// a "field" at this level, that has no corresponding real field in the
			// struct. This means our handling of oneof fields is probably broken.
			if foundField < 0 {
				continue
			}

			// Finally, we can extract the CobaltOptions extension.
			options_extension, err := proto.GetExtension(field.GetOptions(), config.E_CobaltOptions)
			if err == nil {
				if options_extension.(*config.CobaltOptions).HideOnClient {
					rc.Elem().Field(foundField).Set(reflect.Zero(rc.Elem().Field(foundField).Type()))
					continue
				}
			}

			// Recurse for the sub message.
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
	case
		reflect.Uint, reflect.Int,
		reflect.Uint8, reflect.Int8,
		reflect.Uint16, reflect.Int16,
		reflect.Uint32, reflect.Int32,
		reflect.Uint64, reflect.Int64,
		reflect.Float32, reflect.Float64,
		reflect.String, reflect.Bool:
		// These are expected base-cases. It may be extended when more field types are
		// used in the config proto.
		return
	default:
		glog.Exitf("Unexpected type found in protobuf: %v. If this is expected, add another value to the case in filter.go", rc.Kind())
	}
}
