#!/bin/bash
set -euo pipefail

# Script to extract version and metadata from the repository
# Outputs GitHub Actions output format to stdout

# Get commit hash
COMMIT_HASH=$(git rev-parse HEAD)
echo "commit_hash=${COMMIT_HASH}"

# Get flower name from version/RELEASE
FLOWER=$(cat version/RELEASE | tr ' ' '-' | tr '[:upper:]' '[:lower:]' | tr -d '\n')
echo "flower=${FLOWER}"

# Use the existing rstudio-version.sh script to get the version
# Use --build-type=daily to match Jenkins behavior for CI builds
VERSION=$(docker/jenkins/rstudio-version.sh --build-type=daily)
echo "version=${VERSION}"

# Parse version components
# Version format: YYYY.MM.PATCH[-buildtype]+buildno[.proN]
VERSION_MAJOR=$(echo $VERSION | cut -d. -f1)
VERSION_MINOR=$(echo $VERSION | cut -d. -f2)
VERSION_PATCH=$(echo $VERSION | cut -d. -f3 | cut -d- -f1)
VERSION_SUFFIX=$(echo $VERSION | cut -s -d- -f2-)

echo "version_major=${VERSION_MAJOR}"
echo "version_minor=${VERSION_MINOR}"
echo "version_patch=${VERSION_PATCH}"
echo "version_suffix=${VERSION_SUFFIX}"

# Check if Pro version
if echo "${VERSION}" | grep -q "\.pro"; then
  echo "is_pro=true"
else
  echo "is_pro=false"
fi

# Log to stderr for visibility (doesn't interfere with output parsing)
>&2 echo "Version: ${VERSION}"
>&2 echo "Flower: ${FLOWER}"
>&2 echo "Is Pro: $(echo ${VERSION} | grep -q '\.pro' && echo 'true' || echo 'false')"
