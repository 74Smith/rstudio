#!/bin/bash

SRC=$(dirname $(readlink -f $0))

# get the current rstudio node version from the tools script
source ${SRC}/../../../../../dependencies/tools/rstudio-tools.sh

NODE_VERSION=${RSTUDIO_NODE_VERSION}

# location on dev machines
NODE_PATH=${SRC}/../../../../../dependencies/common/node/${NODE_VERSION}/bin
if [ ! -d ${NODE_PATH} ]; then
  # location in docker containers
  NODE_PATH=/opt/rstudio-tools/dependencies/common/node/${NODE_VERSION}/bin
fi
NODE=${NODE_PATH}/node
if [ -x ${NODE} ]; then
  export PATH=${NODE_PATH}:$PATH
  (cd ${SRC} && ${NODE} ./test.mjs)
else
  echo 'unable to find node executable'
  exit 1
fi
