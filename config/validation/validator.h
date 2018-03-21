// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// This file contains the single function call that will be called from go. We
// have it as a separate file to make it clearer what is actually included when
// it is used in cgo. None of the c++ classes can be called directly from cgo.
#ifndef COBALT_CONFIG_VALIDATION_VALIDATOR_H_
#define COBALT_CONFIG_VALIDATION_VALIDATOR_H_

#ifdef __cplusplus
extern "C" {
#endif

// getValidationErrorsForEncodedCobaltConfigProto takes an encoded CobaltConfig
// as a CString and returns an error CString if there was a validation error. A
// return value of "" is considered no error.
//
// It is the caller's responsibility to free both of the CStrings.
char *getValidationErrorsForEncodedCobaltConfigProto(const char *cobalt_config,
                                                     int cobalt_config_len);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // COBALT_CONFIG_VALIDATION_VALIDATOR_H_
