#!/bin/bash

cd ../../../dependencies/common 
./install-overlay
cd ../.. 
cmake -DRSTUDIO_TARGET=Server -S . -B build
cmake --build build --target nginx-1.23.4
cd src/node/snyk-scan
