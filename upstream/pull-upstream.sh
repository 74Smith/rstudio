#!/bin/bash

read -r -d '' USAGE <<- EOF
Usage: ./upstream/pull-upstream.sh [branch]

Pull upstream changes from the open source RStudio repository into the Pro repository.
EOF

if [ "$1" = "--help" ]; then
  printf "%s\n" "${USAGE}"
  exit 0
fi

# get script directory
SCRIPTDIR=$(cd "$(dirname -- "${BASH_SOURCE[0]}")"; pwd -P)

# automatically add upstream remote
# (swallow errors, assuming the remote already exists)
"${SCRIPTDIR}/add-upstream-remote.sh" &> /dev/null

# fail on error
set -e

# determine branch name; default to active branch
if [ -z "$1" ]; then
  BRANCH=$(git rev-parse --abbrev-ref HEAD)
  echo "Merging upstream branch: ${BRANCH}"
else
  BRANCH="$1"
fi

# fetch remote
git fetch

# don't allow merge unless HEAD is the same branch as the origin
if [ "$(git rev-parse "origin/${BRANCH}")" != "$(git rev-parse HEAD)" ]; then
  echo "ERROR: Can't merge, HEAD is not same commit as origin/${BRANCH}"
  exit 1
fi

# don't allow merge if tree is dirty
#if [ -n "$(git status --porcelain)" ]; then
#  echo "ERROR: Can't merge, working tree is dirty"
#  exit 1
#fi

# fetch open source upstream and get the version
git fetch open-source
UPSTREAM_VERSION=$(git rev-parse "open-source/${BRANCH}")

# don't merge if we are already up to date
CURRENT_VERSION=$(cat upstream/VERSION)
if [ "${UPSTREAM_VERSION}" = "${CURRENT_VERSION}" ]; then
  echo "Not merging (already up to date)"
  exit 0
fi

# Find out if a merge is in progress.
STATUS=$(git status)
if [[ "${STATUS}" =~ " unmerged " ]]; then
  echo "Unable to complete pull-upstream due to merge conflicts. Resolve conflicts and then re-run."
  exit 1
elif [[  "${STATUS}" =~ " merging." ]]; then
  git merge --continue
else 
  # perform the merge
  git -c merge.ours.driver=true merge "open-source/${BRANCH}"
fi


# record the version merged and amend the merge commit with it
echo "${UPSTREAM_VERSION}" > upstream/VERSION
git add upstream/VERSION
git commit --amend --reuse-message "${BRANCH}"

