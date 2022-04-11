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
if [ -x ${NODE_PATH}/node ]; then
  (cd ${SRC} && PATH=${NODE_PATH}:$PATH node ./test.mjs)
else
  echo 'unable to find node executable'
  exit 1
fi
