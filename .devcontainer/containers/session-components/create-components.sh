#!/bin/bash

# Usage: ./create-components.sh --branch <branch_name> --version <version>
# Example: ./create-components.sh --branch kousa-dogwood
#          ./create-components.sh --version 2024.11.0-daily+299.pro2

# Parse the arguments
while [[ $# -gt 0 ]]
do
  key="$1"
  case $key in
    -b|--branch)
    BRANCH_NAME="$2"
    shift
    shift
    ;;
    -v|--version)
    VERSION="$2"
    shift
    shift
    ;;
    *)
    shift
    ;;
  esac
done

rm -rf ./rstudio-server

# Create a directory to store the components
mkdir -p ./rstudio-server

# Pull the components from the dailies site e.g. ["session"]["platforms"]["rhel9-x86_64"]["link"]
PLATFORMS=("rhel9-x86_64" "jammy-amd64" "rhel8-x86_64" "focal-amd64" "opensuse15-x86_64")
PLATFORM_VERSIONS=("rhel9" "ubuntu22" "rhel8" "ubuntu18" "opensuse15")

# if branch name is set, then
if [ -n "$BRANCH_NAME" ]; then
  for PLATFORM in "${PLATFORMS[@]}"
  do
    echo "Getting link for $PLATFORM"
    LINK=$(curl -s https://dailies.rstudio.com/rstudio/$BRANCH_NAME/index.json | jq -r ".session.platforms.\"$PLATFORM\".link")
    echo "Downloading $LINK"
    curl -L $LINK -o rstudio-server-$PLATFORM.tar.gz
  done
elif [ -n "$VERSION" ]; then
  for PLATFORM in "${PLATFORMS[@]}"
  do
    echo "Getting link for $PLATFORM"
    PLATFORM_FOLDER=$(echo $PLATFORM | sed 's/-/\//')
    FLAVOR=$(echo $PLATFORM | cut -d'-' -f1)
    ARCH=$(echo $PLATFORM | cut -d'-' -f2)
    DOWNLOAD_VERSION=$(echo $VERSION | sed 's/+/-/')
    LINK="https://s3.amazonaws.com/rstudio-ide-build/session/$PLATFORM_FOLDER/rsp-session-$FLAVOR-$DOWNLOAD_VERSION-$ARCH.tar.gz"
    echo "Downloading $LINK"
    curl -L $LINK -o rstudio-server-$PLATFORM.tar.gz
  done
else
  echo "Branch name is not set"
  exit 1
fi

# Extract the components
for PLATFORM in "${PLATFORMS[@]}"
do
  mkdir -p ./$PLATFORM
  echo "Extracting $PLATFORM"
  tar -xzf rstudio-server-$PLATFORM.tar.gz -C ./$PLATFORM --strip-components 1
done

PLATFORM_SPECIFIC_BINARIES=("bin/filebase" "bin/rpostback" "bin/rsandbox" "bin/rserver-launcher" "bin/rserver-url" "bin/rsession")

# First, copy everything from focal to rstudio-server
cp -r ./focal-amd64/* ./rstudio-server

# Remove the platform specific binaries
for PLATFORM in "${PLATFORM_SPECIFIC_BINARIES[@]}"
do
  rm -f ./rstudio-server/$PLATFORM
done

# Copy the platform specific binaries from the respective platform
i=0
for PLATFORM in "${PLATFORMS[@]}"
do
  for PLATFORM_BINARY in "${PLATFORM_SPECIFIC_BINARIES[@]}"
  do
    # create the platform directory
    PLATFORM_VERSION=${PLATFORM_VERSIONS[$i]}
    mkdir -p ./rstudio-server/bin/$PLATFORM_VERSION
    cp -r ./$PLATFORM/$PLATFORM_BINARY ./rstudio-server/bin/$PLATFORM_VERSION
  done
  i=$((i+1))
done

# Cleanup
for PLATFORM in "${PLATFORMS[@]}"
do
  rm -rf ./$PLATFORM
  rm -f rstudio-server-$PLATFORM.tar.gz
done
