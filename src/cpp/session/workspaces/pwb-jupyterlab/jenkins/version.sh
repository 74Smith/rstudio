#!/usr/bin/env bash

# version.sh
#
# This script calculates official Posit Workbench JupyterLab Extension build numbers
# based on information provided via cli and observed in the local repository.
#
# The commit-counting logic here mirrors the logic in docker/jenkins/rstudio-version.sh
# for PWB/IDE products, but in a much simpler fashion, and using a seperate BASE_COMMIT
# for this extension.
# 
# Every build of the Workbench JupyterLab Extension results in a new patch release,
# formatted as:
#
#    major.minor.patch
# 
#    <major.minor> is provided to this script and incremented manually by the developer.
#    <patch> is calculated by this script based on the number of commits since the
#    commit stored in the BASE_COMMIT file.

# The script is typically used by the build script to get the build version,
# but it can also be invoked manually. Pass "debug" as the last parameter to
# see what the script would do.

# abort on error
set -e

EXT_ROOT_DIR="$(readlink -f $(dirname "${BASH_SOURCE[0]}")/..)"

function usage() {
    echo "Usage: version.sh major.minor [debug]"
}

function help() {
    echo "Calculates the build number for the Posit Workbench JupyterLab Extension"
    usage
    echo "  major.minor: The major and minor version numbers (e.g., 1.23)"
    echo "  debug: (optional) Print additional output"
    exit 0
}

function log() { 
    if [[ $DEBUG = true ]]; then 
        echo "$@"
    fi
}

if [[ "$#" -lt 1 ]]; then
    help
    exit 1
fi

# read arguments
# Check if command is for old version of this script that expected "get" or "bump" as first argument. Can probably be removed in the future.
SHOULD_BE_VERSION=$1
if [[ $SHOULD_BE_VERSION == "get" || $SHOULD_BE_VERSION == "bump" ]]; then
    echo "Invalid argument: $SHOULD_BE_VERSION. Expected major.minor version number."
    usage
    exit 1
fi
VERSION="$SHOULD_BE_VERSION"

if [[ "$2" == "debug" ]]; then
    DEBUG=true
else
    DEBUG=false
fi

if [[ $DEBUG = false ]]; then
    EXTRA_CP_ARGS=--quiet
fi

BASE_COMMIT_FILE="$EXT_ROOT_DIR/jenkins/BASE_COMMIT"
if [ -e $BASE_COMMIT_FILE ]; then
    BASE_COMMIT="$(cat "$BASE_COMMIT_FILE" | tr -d '[:space:]')"
    log "Using SHA from BASE_COMMIT file: $BASE_COMMIT"
else
    echo "The ${BASE_COMMIT_FILE} file does not exist. A build version could not be generated. Run set-base-commit.sh to generate the BASE_COMMIT file" >&2
    exit 1
fi

PATCH=$(git rev-list ${BASE_COMMIT}..HEAD --count --no-merges -- ${EXT_ROOT_DIR} )

EXT_VERSION="$VERSION.$PATCH"
echo "$EXT_VERSION"
