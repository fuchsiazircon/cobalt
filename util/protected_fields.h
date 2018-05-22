// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <mutex>

namespace cobalt {
namespace util {

template <class Fields>
class ProtectedFields {
 public:
  class LockedFields {
   public:
    Fields& operator*() const { return *fields_; }
    Fields* operator->() const { return fields_; }
    Fields* get() const { return fields_; }

   private:
    friend class ProtectedFields;

    LockedFields(Fields* fields, std::unique_lock<std::mutex> lock)
        : fields_(fields), lock(std::move(lock)) {}

    Fields* fields_;

   public:
    std::unique_lock<std::mutex> lock;
  };

  LockedFields Lock() {
    return LockedFields(&fields_, std::unique_lock<std::mutex>(mutex_));
  }

 private:
  std::mutex mutex_;
  Fields fields_;
};

}  // namespace util
}  // namespace cobalt
