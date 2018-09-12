#!/bin/bash
docker build -t rstudio:session-centos6 -f ./Dockerfile.rsp-session-centos6-x86_64 .
docker build -t rsp:R-3.4.2 -f ./Dockerfile.r-3.4.3-centos6-x86_64 .
