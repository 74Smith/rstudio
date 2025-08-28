#!/bin/bash

cd ../../../dependencies/common 
./install-overlay
cd ../.. 
cmake -DRSTUDIO_TARGET=Server -S . -B build
cmake --build build --target nginx-1.29.1
cd src/node/snyk-scan
