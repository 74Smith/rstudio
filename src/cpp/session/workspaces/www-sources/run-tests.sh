#!/bin/bash

SRC=$(dirname $(readlink -f $0))

# get the current rstudio node version from the tools script
source ${SRC}/../../../../../dependencies/tools/rstudio-tools.sh

NODE_VERSION=${RSTUDIO_NODE_VERSION}
NODE_PATH=${SRC}/../../../../../dependencies/common/node/${NODE_VERSION}/bin/node
if [ -x ${NODE_PATH} ]; then
  (cd ${SRC} && ${NODE_PATH} ./test.mjs)
else
  echo 'unable to find node executable'
  exit 1 
fi
