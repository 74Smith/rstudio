#!/usr/bin/env bash

# Helper script to generate the BASE_COMMIT file for the Posit Workbench JupyterLab Extension
#
# The BASE_COMMIT file is the reference point for determining determining a build's patch number: ie, the number of commits since the base commit.

# abort on error
set -e

EXT_ROOT_DIR="$(readlink -f $(dirname "${BASH_SOURCE[0]}")/..)"

BASE_COMMIT_SHA=$(git rev-parse HEAD)

BASE_COMMIT_FILE="${EXT_ROOT_DIR}/jenkins/BASE_COMMIT"

# Create the base commit file using the base commit sha
echo "${BASE_COMMIT_SHA}" > $BASE_COMMIT_FILE
