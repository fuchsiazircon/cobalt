# Copyright 2018 The Fuchsia Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.

FROM cobalt-common

RUN apt-get update -y && \
    apt-get install ca-certificates -y

COPY prober /usr/local/bin/

ENTRYPOINT ["prober"]
