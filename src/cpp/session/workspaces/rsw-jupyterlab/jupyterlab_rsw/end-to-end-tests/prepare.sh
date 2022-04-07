#!/bin/bash
# Copyright (c) 2020, Project Jupyter Contributors.
# All rights reserved.

set -e

yarn install
echo Will run 'wait-for-it' $*
$(dirname $0)/wait-for-it.sh $*
