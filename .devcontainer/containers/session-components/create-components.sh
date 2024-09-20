#!/bin/bash

# Usage: ./create-components.sh <BRANCH_NAME>

BRANCH_NAME=$1

if [ -z "$BRANCH_NAME" ]; then
  echo "Usage: ./create-components.sh <BRANCH_NAME>"
  exit 1
fi

rm -rf ./rstudio-server

# Create a directory to store the components
mkdir -p ./rstudio-server

# Pull the components from the dailies site e.g. ["session"]["platforms"]["rhel9-x86_64"]["link"]
PLATFORMS=("rhel9-x86_64" "jammy-amd64" "rhel8-x86_64" "focal-amd64" "opensuse15-x86_64")

# for PLATFORM in "${PLATFORMS[@]}"
do
  echo "Getting link for $PLATFORM"
  LINK=$(curl -s https://dailies.rstudio.com/rstudio/$BRANCH_NAME/index.json | jq -r ".session.platforms.\"$PLATFORM\".link")
  echo "Downloading $LINK"
  curl -L $LINK -o rstudio-server-$PLATFORM.tar.gz
done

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
for PLATFORM in "${PLATFORMS[@]}"
do
  for PLATFORM_BINARY in "${PLATFORM_SPECIFIC_BINARIES[@]}"
  do
    # create the platform directory
    mkdir -p ./rstudio-server/bin/$PLATFORM
    cp -r ./$PLATFORM/$PLATFORM_BINARY ./rstudio-server/bin/$PLATFORM
  done
done

# Cleanup
for PLATFORM in "${PLATFORMS[@]}"
do
  rm -rf ./$PLATFORM
done
