#!/bin/bash

cd ../../../dependencies/common 
./install-overlay
cd ../.. 
cmake -DRSTUDIO_TARGET=Server -S . -B build
cmake --build build --target nginx-1.24.0
cd src/node/snyk-scan
