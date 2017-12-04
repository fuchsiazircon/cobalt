#!/bin/bash
#
# Copyright 2017 The Fuchsia Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
#
# Installs cobalt dependencies on a developer's machine. This script should
# be run a developer's machine, but not on a build bod, after setup.sh is run.
# A developer normally runs this by invoking cobaltb.py setup -dev.

set -e

readonly SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
readonly PREFIX="${SCRIPT_DIR}/sysroot"
readonly GCLOUD_DIR="${PREFIX}/gcloud"

export PATH="${PREFIX}/bin:${GCLOUD_DIR}/google-cloud-sdk/bin:${PATH}"
export LD_LIBRARY_PATH="${PREFIX}/lib"

# Install go dependencies
export GOPATH="${PREFIX}/go"
if [[ ! -d "${GOPATH}/src/cloud.google.com/go/bigtable" ]] ; then
    echo Installing the bigtable client for go
    mkdir -p ${GOPATH}
    ${GOROOT}/bin/go get cloud.google.com/go/bigtable
fi

echo Installing additional gcloud components
${GCLOUD_DIR}/google-cloud-sdk/bin/gcloud --quiet components install bigtable kubectl
