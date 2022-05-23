#! /bin/bash

if [[ $1 != "dev" ]]; then
# regular
./node_modules/.bin/ts-node --esm -O '{ "module": "commonjs" }' ./src/client/MockServerImpl.ts
fi

if [[ $1 == "dev" ]]; then
# for debugging
printf "\x1B[;33mdev\x1B[;m\n"
TS_NODE_COMPILER_OPTIONS='{ "module": "commonjs" }' node --inspect=0.0.0.0 -r ts-node/register ./src/client/MockServerImpl.ts
fi
