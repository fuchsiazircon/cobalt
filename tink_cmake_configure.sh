#!/bin/bash

TINK_SOURCE_DIR=$1
TINK_INSTALL_DIR=$2
TINK_INCLUDE_DIR=$2/src/tink_external_project-build/include

mkdir -p ${TINK_INCLUDE_DIR}/tink ${TINK_INCLUDE_DIR}/proto

find ${TINK_SOURCE_DIR} -name "*.h" -exec bash -c 'SHORT_PATH=${0#${1}/} && NEW_PATH=$2/tink/${SHORT_PATH} &&  mkdir -p ${NEW_PATH%/*.h} && cp $0 $NEW_PATH' "{}" ${TINK_SOURCE_DIR} ${TINK_INCLUDE_DIR} \;
