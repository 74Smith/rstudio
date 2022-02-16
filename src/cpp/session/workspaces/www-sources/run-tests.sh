SRC=$(dirname $(readlink -f $0))
NODE_VERSION=14.17.5
NODE_PATH=${SRC}/../../../../../dependencies/common/node/${NODE_VERSION}/bin/node
if [ -x ${NODE_PATH} ]; then
  (cd ${SRC} && ${NODE_PATH} ./test.mjs)
else
  echo 'unable to find node executable'
  exit 1 
fi
