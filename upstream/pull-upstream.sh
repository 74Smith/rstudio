#!/bin/bash

set -e

git fetch open-source
git merge open-source/master

echo `git rev-parse open-source/master` > upstream/VERSION

