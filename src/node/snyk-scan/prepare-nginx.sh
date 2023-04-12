#!/bin/bash

cd ../../../dependencies/common 
./install-overlay
cd ../.. 
cmake -S . -B build
cmake --build build --target nginx-1.20.1
cd src/node/snyk-scan