#!/bin/bash

# fail on error
set -e

# determine branch (default to master)
BRANCH=master
if [ "$1" != "" ]
then
  BRANCH=$1
fi

# fetch remote
git fetch

# don't allow merge unless HEAD is theh same branch as the origin
if [ "`git rev-parse origin/$BRANCH`" != "`git rev-parse HEAD`" ]
then
  echo "ERROR: Can't merge, HEAD is not same commit as origin/$BRANCH"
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
UPSTREAM_VERSION=`git rev-parse open-source/$BRANCH`

# don't merge if we are already up to date
CURRENT_VERSION=`cat upstream/VERSION`
if [ $UPSTREAM_VERSION == $CURRENT_VERSION ]
then
  echo "Not merging (already up to date)"
  exit 0
fi

# perform the merge
git merge open-source/$BRANCH

# record the version merged and amend the merge commit with it
echo $UPSTREAM_VERSION > upstream/VERSION
git add upstream/VERSION
git commit --amend --reuse-message $BRANCH

