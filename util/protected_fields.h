// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_UTIL_PROTECTED_FIELDS_H_
#define COBALT_UTIL_PROTECTED_FIELDS_H_

#include <mutex>

namespace cobalt {
namespace util {

template <class Fields>
class ProtectedFields {
 public:
  class LockedFields {
   public:
    Fields* operator->() { return fields_; }
    Fields operator*() { return fields_; }

   private:
    friend class ProtectedFields;
    LockedFields(std::mutex* mutex, Fields* fields)
        : lock_(*mutex), fields_(fields) {}

    std::unique_lock<std::mutex> lock_;
    Fields* fields_;
  };

  class ConstLockedFields {
   public:
    const Fields* operator->() { return fields_; }
    const Fields operator*() { return fields_; }

   private:
    friend class ProtectedFields;
    ConstLockedFields(std::mutex* mutex, const Fields* fields)
        : lock_(*mutex), fields_(fields) {}

    std::unique_lock<std::mutex> lock_;
    const Fields* fields_;
  };

  LockedFields lock() { return LockedFields(&mutex_, &fields_); }
  ConstLockedFields const_lock() const {
    return ConstLockedFields(&mutex_, &fields_);
  }

 private:
  mutable std::mutex mutex_;
  Fields fields_;
};

}  // namespace util
}  // namespace cobalt

#endif  // COBALT_UTIL_PROTECTED_FIELDS_H_
