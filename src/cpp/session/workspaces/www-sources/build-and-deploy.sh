#!/bin/bash

# build project
./node_modules/.bin/webpack "$@"

# copy built files to local install
(cd ./auto-deploy && sudo ./deploy.sh)
