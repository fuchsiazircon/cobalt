// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_FUNCTION_H_
#define COBALT_FUNCTION_H_

#if defined(__Fuchsia__)
#include "lib/fit/function.h"
#define FUNCTION_TYPE fit::function
#endif

#endif  // COBALT_FUNCTION_H_
