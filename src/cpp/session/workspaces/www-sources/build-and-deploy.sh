#!/bin/bash

echo $(which node)

# build project
node ./webpack-build.mjs $@

# copy built files to local install
(cd ./auto-deploy && sudo ./deploy.sh)
