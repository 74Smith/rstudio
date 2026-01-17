#!/bin/bash

cd ../../../dependencies/common 
./install-overlay || echo "Warning: install-overlay exited during the install stages that we don't need for snyk operations"
cd ../.. 
cmake -DRSTUDIO_INSTALL_BIN="/tmp" -DRSTUDIO_INSTALL_SUPPORTING="/tmp" -DRSTUDIO_DEPENDENCIES_DIR="$(pwd)/dependencies" -S src/cpp/server/nginx/ -B build.nginx/
cmake --build build.nginx
cd src/node/snyk-scan
