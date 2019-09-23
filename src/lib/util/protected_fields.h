// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LIB_UTIL_PROTECTED_FIELDS_H_
#define COBALT_SRC_LIB_UTIL_PROTECTED_FIELDS_H_

#include <mutex>
#include <shared_mutex>

namespace cobalt::util {

// ProtectedFields is a useful abstraction for having an object that is
// protected by a mutex.
//
// Example usage:
//
// struct SafeField {
//   int protected_int;
// };
// ProtectedFields<SafeField> protected_fields;
// protected_fields.lock()->protected_int = 100;
// LOG(INFO) << "Current protected_int: " <<
//              protected_fields.const_lock()->protected_int;
//
template <class Fields, class Mutex, class ConstLock>
class BaseProtectedFields {
 public:
  // BaseLockedFieldsPtr holds a pointer to Fields, as well a
  // unique_lock<mutex>.
  //
  // The semantics of this object is similar to a pointer.
  //
  // Implements:
  // - *BasicLockable*: This allows ProtectedFields objects to be used as the lock value in the wait
  //                    methods of std::condition_variable_any.
  template <class InnerFields, class LockType>
  class BaseLockedFieldsPtr {
   public:
    InnerFields* fields() { return fields_; }
    /*InnerFields* operator->() { return fields_; }
    InnerFields& operator*() { return *fields_; }*/

    // Blocks until a lock can be obtained for the current execution agent (thread, process, task).
    // If an exception is thrown, no lock is obtained. Additionally, after the lock is obtained, the
    // inner fields become available again.
    void lock() {
      lock_.lock();
      std::swap(fields_, hidden_fields_);
    }

    // Releases the lock held by the execution agent. Throws no exceptions. Additionally, after the
    // lock is released, the inner fields are no longer accessible.
    //
    // Requires: The current execution agent should hold the lock.
    void unlock() {
      std::swap(fields_, hidden_fields_);
      lock_.unlock();
    }

    // Resets the ConstLockedFieldsPtr.
    //
    // After this point, the associated mutex is no longer locked, and the inner fields are no
    // longer available.
    void reset() {
      lock_.unlock();
      fields_ = nullptr;
    }

   private:
    friend class BaseProtectedFields;
    BaseLockedFieldsPtr(Mutex* mutex, InnerFields* fields) : lock_(*mutex), fields_(fields) {}

    LockType lock_;
    InnerFields* fields_;
    InnerFields* hidden_fields_;

   public:
    // Disable copy/assign. Only allow move.
    BaseLockedFieldsPtr(BaseLockedFieldsPtr&&) noexcept = default;
    BaseLockedFieldsPtr& operator=(BaseLockedFieldsPtr&&) noexcept = default;
    BaseLockedFieldsPtr& operator=(const BaseLockedFieldsPtr&) = delete;
    BaseLockedFieldsPtr(const BaseLockedFieldsPtr&) = delete;
  };

  // Alias LockedFieldsPtrImpl for const and non-const variants.
  using LockedFieldsPtr = BaseLockedFieldsPtr<Fields, std::unique_lock<Mutex>>;
  using ConstLockedFieldsPtr = BaseLockedFieldsPtr<const Fields, ConstLock>;

  LockedFieldsPtr lock() { return LockedFieldsPtr(&mutex_, &fields_); }
  ConstLockedFieldsPtr const_lock() const { return ConstLockedFieldsPtr(&mutex_, &fields_); }

 private:
  mutable Mutex mutex_;
  Fields fields_;

 public:
  BaseProtectedFields& operator=(const BaseProtectedFields&) = delete;
  BaseProtectedFields(const BaseProtectedFields&) = delete;
  BaseProtectedFields() = default;
};

// The base implementation of ProtectedFields. Uses standard mutexes.
template <class Fields>
using ProtectedFields = BaseProtectedFields<Fields, std::mutex, std::unique_lock<std::mutex>>;

// A ProtectedFields implementation that supports Reader/Writer semantics. (const_lock is a reader
// lock, lock is a writer lock)
template <class Fields>
using RWProtectedFields =
    BaseProtectedFields<Fields, std::shared_mutex, std::shared_lock<std::shared_mutex>>;

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_PROTECTED_FIELDS_H_
