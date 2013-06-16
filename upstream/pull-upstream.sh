#!/bin/bash

# fail on error
set -e

# fetch remote
git fetch

# don't allow merge unless HEAD is origin/master
if [ "`git rev-parse origin/master`" != "`git rev-parse HEAD`" ]
then
  echo "ERROR: Can't merge, HEAD is not same commit as origin/master"
  exit 1
fi

# don't allow merge if tree is dirty
if [ "`git status --porcelain`" != "" ]
then
  echo "ERROR: Can't merge, working tree is dirty"
  exit 1
fi

# fetch open source upstream and get the version
git fetch open-source
UPSTREAM_VERSION=`git rev-parse open-source/master`

# don't merge if we are already up to date
CURRENT_VERSION=`cat upstream/VERSION`
if [ $UPSTREAM_VERSION == $CURRENT_VERSION ]
then
  echo "Not merging (already up to date)"
  exit 0
fi

# perform the merge
git merge open-source/master

# record the version merged
echo $UPSTREAM_VERSION > upstream/VERSION

# amend the merge commit with the updated version file
git add upstream/VERSION
git commit --amend --reuse-message master

