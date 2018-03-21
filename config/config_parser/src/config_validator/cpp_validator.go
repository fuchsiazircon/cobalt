// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package config_validator

// #include <stdlib.h>
// #include "config/validation/validator.h"
import "C"

import (
	"config"
	"fmt"
	"unsafe"

	"github.com/golang/protobuf/proto"
)

// validateWithCPPValidation wraps around the c++ validation library so we can
// run the same validation code in c++ and in the config_parser.
func validateWithCPPValidation(config *config.CobaltConfig) (err error) {
	data, err := proto.Marshal(config)
	if err != nil {
		return err
	}
	dataBytes := C.CBytes(data)
	defer C.free(dataBytes)

	response := C.getValidationErrorsForEncodedCobaltConfigProto((*C.char)(dataBytes), (C.int)(len(data)))
	defer C.free(unsafe.Pointer(response))

	responseStr := C.GoString(response)

	if responseStr != "" {
		return fmt.Errorf(responseStr)
	}

	return nil
}
