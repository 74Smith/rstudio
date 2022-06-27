#!/bin/bash
# Pulled from https://github.com/jupyterlab/extension-examples

# Copyright (c) 2020, Project Jupyter Contributors.
# All rights reserved.

set -e

yarn install
echo Will run 'wait-for-it' $*
$(dirname $0)/wait-for-it.sh $*
