#!/bin/bash

curl -Ls https://github.com/r-lib/rig/releases/download/latest/rig-linux-$(arch)-latest.tar.gz |
  tar xz -C /usr/local

for version in $R_VERSIONS; do
  rig add $version --without-cran-mirror
done
