// Copyright 2022 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LIB_UTIL_NOT_NULL_H_
#define COBALT_SRC_LIB_UTIL_NOT_NULL_H_

#include <memory>

namespace cobalt::util {

template <class T>
class MovableUniqueNotNullPtr;

template <class T>
class UniqueNotNullPtr {
 private:
  // Private constructor. ptr *must* be non null.
  template <typename U>
  explicit UniqueNotNullPtr(std::unique_ptr<U> ptr) : ptr_(std::move(ptr)) {}

 public:
  template <class U>
  void swap(UniqueNotNullPtr<U>& other) noexcept {
    other.ptr_.swap(ptr_);
  }

  template <class U>
  void swap(MovableUniqueNotNullPtr<U>& other) noexcept {
    other.ptr_.swap(ptr_);
  }

  template <class U>
  void swap(MovableUniqueNotNullPtr<U>&& other) noexcept {
    other.ptr_.swap(ptr_);
  }

  template <typename U>
  explicit UniqueNotNullPtr(MovableUniqueNotNullPtr<U>&& other) : ptr_(std::move(other.ptr_)) {}

  T* get() const noexcept { return ptr_.get(); }
  T* operator->() { return ptr_.operator->(); }
  T& operator*() { return ptr_.operator*(); }

 private:
  std::unique_ptr<T> ptr_;

  // Disable copy and move
  UniqueNotNullPtr(UniqueNotNullPtr const&) = delete;
  UniqueNotNullPtr(UniqueNotNullPtr&&) = delete;
};

// The movable form of UniqueNotNullPtr. This type should only be used for return values, or
// otherwise passed as arguments. Once the value is stored, it should be converted to a
// UniqueNotNullPtr which cannot be moved again.
template <class T>
class MovableUniqueNotNullPtr {
 private:
  template <typename U, class... Args>
  friend constexpr MovableUniqueNotNullPtr<U> MakeUniqueNotNullPtr(Args&&... args);

  template <typename U, typename V, class... Args>
  friend constexpr MovableUniqueNotNullPtr<V> WrapUniqueNotNullPtrOrDefault(
      std::unique_ptr<V>&& other, Args&&... args);

  friend class UniqueNotNullPtr<T>;

  // Private constructor. ptr *must* be non null.
  template <typename U>
  explicit MovableUniqueNotNullPtr(std::unique_ptr<U> ptr) : ptr_(std::move(ptr)) {}

 public:
  template <typename U>
  explicit MovableUniqueNotNullPtr(MovableUniqueNotNullPtr<U>&& other)
      : ptr_(std::move(other.ptr_)) {}

 private:
  std::unique_ptr<T> ptr_;
};

template <typename T, class... Args>
constexpr MovableUniqueNotNullPtr<T> MakeUniqueNotNullPtr(Args&&... args) {
  return MovableUniqueNotNullPtr<T>(std::make_unique<T>(std::forward<Args>(args)...));
}

template <typename T, typename U, class... Args>
constexpr MovableUniqueNotNullPtr<U> WrapUniqueNotNullPtrOrDefault(std::unique_ptr<U>&& other,
                                                                   Args&&... args) {
  if (other) {
    return MovableUniqueNotNullPtr<U>(std::move(other));
  }
  return MovableUniqueNotNullPtr<U>(std::make_unique<T>(std::forward<Args>(args)...));
}

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_NOT_NULL_H_
