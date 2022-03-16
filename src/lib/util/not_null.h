// Copyright 2022 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LIB_UTIL_NOT_NULL_H_
#define COBALT_SRC_LIB_UTIL_NOT_NULL_H_

#include <memory>

namespace cobalt::util {

template <class T>
class UniqueNotNullPtr {
 private:
  template <typename U, class... Args>
  friend constexpr UniqueNotNullPtr<U> MakeUniqueNotNullPtr(Args&&... args);

  template <typename U, typename V, class... Args>
  friend constexpr UniqueNotNullPtr<V> WrapUniqueNotNullPtrOrDefault(std::unique_ptr<V>&& other,
                                                                     Args&&... args);

  // Private constructor. ptr *must* be non null.
  template <typename U>
  explicit UniqueNotNullPtr(std::unique_ptr<U> ptr) : ptr_(std::move(ptr)) {}

 public:
  template <class U>
  void swap(UniqueNotNullPtr<U>& other) noexcept {
    other.ptr_.swap(ptr_);
  }

  T* get() const noexcept { return ptr_.get(); }
  T* operator->() { return ptr_.operator->(); }
  T& operator*() { return ptr_.operator*(); }

 private:
  std::unique_ptr<T> ptr_;

  // Disable copy and move
  UniqueNotNullPtr(UniqueNotNullPtr const&) = delete;
  UniqueNotNullPtr(UniqueNotNullPtr&&) = delete;
};

template <typename T, class... Args>
constexpr UniqueNotNullPtr<T> MakeUniqueNotNullPtr(Args&&... args) {
  return UniqueNotNullPtr<T>(std::make_unique<T>(std::forward<Args>(args)...));
}

template <typename T, typename U, class... Args>
constexpr UniqueNotNullPtr<U> WrapUniqueNotNullPtrOrDefault(std::unique_ptr<U>&& other,
                                                            Args&&... args) {
  if (other) {
    return UniqueNotNullPtr<U>(std::move(other));
  }
  return UniqueNotNullPtr<U>(std::make_unique<T>(std::forward<Args>(args)...));
}

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_NOT_NULL_H_
