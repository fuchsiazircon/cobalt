// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

//! Strong types for use with the rust client library code.
macro_rules! make_types {
    ($($name:ident: $ty:ty),+,) => {
        make_types!($($name:$ty),+);
    };

    ($($name:ident: $ty:ty),+) => {
        $(
            #[derive(Clone, Hash, Eq, PartialEq, Ord, PartialOrd)]
            pub struct $name(pub $ty);

            impl From<$ty> for $name {
                fn from(value: $ty) -> Self {
                    Self(value)
                }
            }

            impl Into<$ty> for $name {
                fn into(self) -> $ty {
                    self.0
                }
            }
        )+
    };
}

make_types! {
    CustomerId: u32,
    CustomerName: String,
    ProjectId: u32,
    ProjectName: String,
    MetricId: u32,
}
