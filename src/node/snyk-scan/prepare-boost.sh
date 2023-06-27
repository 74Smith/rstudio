#!/bin/bash

pushd "$(dirname "${BASH_SOURCE[0]}")/../../../"

source ./dependencies/tools/rstudio-tools.sh
BOOST_VERSION=boost_1_78_0
BOOST_TAR=$BOOST_VERSION.tar.bz2
BOOST_BUILD_DIR=boost-tempdir

if [[ -d ${BOOST_BUILD_DIR} ]]; then
  echo "${BOOST_BUILD_DIR} already exists, exiting"
  popd
  exit 0
fi

# download boost
BOOST_URL="https://s3.amazonaws.com/rstudio-buildtools/Boost/${BOOST_TAR}"
download "${BOOST_URL}"

# untar source (remove existing)
rm -rf "${BOOST_BUILD_DIR}"
mkdir -p "${BOOST_BUILD_DIR}"

pushd "${BOOST_BUILD_DIR}"
tar --bzip2 -xf "../${BOOST_TAR}"
popd

# remove original tar file
rm ${BOOST_TAR}

popd
