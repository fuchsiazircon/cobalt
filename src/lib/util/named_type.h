// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LIB_UTIL_NAMED_TYPE_H_
#define COBALT_SRC_LIB_UTIL_NAMED_TYPE_H_

#include <type_traits>
#include <utility>
namespace cobalt::util {

template <typename T>
using IsNotReference = typename std::enable_if<!std::is_reference<T>::value, void>::type;

template <typename T, typename Tag, template <typename> class... Traits>
class NamedType : public Traits<NamedType<T, Tag, Traits...>>... {
 public:
  explicit constexpr NamedType(T const& value) : value_(value) {}

  template <typename T_ = T, typename = IsNotReference<T_>>
  explicit constexpr NamedType(T&& value) : value_(std::move(value)) {}

  [[nodiscard]] constexpr T& get() { return value_; }
  [[nodiscard]] constexpr std::remove_reference_t<T> const& get() const { return value_; }

 private:
  T value_;
};

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_NAMED_TYPE_H_
