// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_SRC_LIB_UTIL_NAMED_TYPE_H_
#define COBALT_SRC_LIB_UTIL_NAMED_TYPE_H_

namespace cobalt::util {

template <typename T, typename Tag, template <typename> class... Traits>
class NamedType : public Traits<NamedType<T, Tag, Traits...>>... {
 public:
  explicit NamedType(T const& value) : value_(value) {}
  T& get() { return value_; }
  T const& get() const { return value_; }

 private:
  T value_;
};

template <typename T, template <typename> class Type>
struct Underlying {
  constexpr T& underlying() { return static_cast<T&>(*this); }
  constexpr T const& underlying() const { return static_cast<T const&>(*this); }
};

template <typename T>
struct Comparable : Underlying<T, Comparable> {
  constexpr bool operator<(T const& other) const { return this->underlying().get() < other.get(); }
  constexpr bool operator>(T const& other) const { return this->underlying().get() > other.get(); }
  constexpr bool operator<=(T const& other) const {
    return this->underlying().get() <= other.get();
  }
  constexpr bool operator>=(T const& other) const {
    return this->underlying().get() >= other.get();
  }
  friend constexpr bool operator==(Comparable<T> const& self, T const& other) {
    return !(self < other) && !(other.get() < self.underlying().get());
  }
};

}  // namespace cobalt::util

#endif  // COBALT_SRC_LIB_UTIL_NAMED_TYPE_H_
