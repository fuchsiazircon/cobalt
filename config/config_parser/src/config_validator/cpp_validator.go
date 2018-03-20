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

func validateWithCPPValidation(config *config.CobaltConfig) (err error) {
	data, err := proto.Marshal(config)
	if err != nil {
		return err
	}
	dataBytes := C.CBytes(data)
	defer C.free(dataBytes)

	response := C.getValidationErrorsForEncodedProto((*C.char)(dataBytes), (C.int)(len(data)))
	defer C.free(unsafe.Pointer(response))

	responseStr := C.GoString(response)

	if responseStr != "" {
		return fmt.Errorf(responseStr)
	}

	return nil
}
