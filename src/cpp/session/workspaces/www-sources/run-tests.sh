NODE_PATH=../../../../../dependencies/common/node/*/bin/node 
if [ -x ${NODE_PATH} ]; then
  ${NODE_PATH} ./test.mjs
else
  echo 'unable to find node executable'
  exit 1 
fi
