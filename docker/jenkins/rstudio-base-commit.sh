#!/usr/bin/env bash

set -e

RSTUDIO_ROOT_DIR="$(readlink -f $(dirname "${BASH_SOURCE[0]}")/../..)"

FLOWER=""
if [ -e "$RSTUDIO_ROOT_DIR/version/RELEASE" ]; then
    FLOWER="$(cat "$RSTUDIO_ROOT_DIR/version/RELEASE" | tr '[ ]' '-' | tr -d '[:space:]' | tr '[:upper:]' '[:lower:]')"
else
    echo "The $RSTUDIO_ROOT_DIR/version/RELEASE file does not exist. A build version could not be generated" >&2
    exit 1
fi

BASE_COMMIT_FILE="$RSTUDIO_ROOT_DIR/version/base_commit/$FLOWER.BASE_COMMIT"
if [ -e $BASE_COMMIT_FILE ]; then
    BASE_COMMIT="$(cat "$BASE_COMMIT_FILE" | tr -d '[:space:]')"
    echo "$BASE_COMMIT"
else
    echo "The ${BASE_COMMIT_FILE} file does not exist. A build version could not be generated" >&2
    exit 1
fi