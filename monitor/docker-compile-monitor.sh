#!/usr/bin/env bash

# RStudio Monitor Docker Compilation Helper
#
# The purpose of this script is to make it easy to compile monitor under 
# Docker on a development machine, so it's easy to iterate when making 
# platform-specific changes or configuration changes.
# 
# The syntax is as follows:
#
#     docker-compile-monitor.sh DISTRO-NAME PRODUCT-NAME [VERSION] [VARIANT]
#
# where the distro name represents the platform and architecture, the product 
# name is connect, shiny-server, or rstudio-pm, and the version is the number to 
# assign to the resulting build.
#
# For example:
# 
#     docker-compile-monitor.sh centos6 connect 1.3.345
#
# will produce an archive of RStudio Monitor from the centos6 container, 
# with build version 1.3.345, in your package/linux/ directory.
#
# For convenience, this script will build the required image if it doesn't
# exist, but for efficiency, this script does not attempt rebuild the image if
# it's already built. If you're iterating on the Dockerfiles themselves, you'll
# want to use "docker build" directly until you're happy with the
# configuration, then use this script to test a build under the new config.
#
# To produce a debug build, set the environment variable CMAKE_BUILD_TYPE to
# "Debug" before invoking the script.

# friendly names for arguments
IMAGE_SHORT=$1
PRODUCT=$2
VERSION=$3
VARIANT=$4

# abort on error
set -e

# set destination folder
PKG_DIR=$(pwd)/package
mkdir -p "$PKG_DIR"

# move to the repo root (script's grandparent directory)
cd "$(dirname ${BASH_SOURCE[0]})/.."
REPO=monitor

# configure product-specific values
case "$PRODUCT" in
   connect)
      LIMELM_VERSION_GUID="26cdb53e54884bf5e320f6.80122402"
      LICENSE_MANAGER_DEFAULT_PORT="8999"
      LICENSE_MANAGER_VERIFY_CONFIG="/var/lib/rstudio-connect/verify"
      LICENSE_MANAGER_USER_VERIFY_CONFIG="rstudio-connect"
      LICENSE_MANAGER_INSTALL_BIN="rstudio-connect/bin"
      ;;
   shiny-server)
      LIMELM_VERSION_GUID="296230ab521f71bda38644.77765835"
      LICENSE_MANAGER_DEFAULT_PORT="8979"
      LICENSE_MANAGER_VERIFY_CONFIG="/var/lib/shiny-server/verify"
      LICENSE_MANAGER_USER_VERIFY_CONFIG="shiny-server"
      LICENSE_MANAGER_INSTALL_BIN="shiny-server/bin"
      ;;
   rstudio-pm)
      LIMELM_VERSION_GUID="c377c155981f38032a617.51222781"
      LICENSE_MANAGER_DEFAULT_PORT="8969"
      LICENSE_MANAGER_VERIFY_CONFIG="/var/lib/rstudio-pm/verify"
      LICENSE_MANAGER_USER_VERIFY_CONFIG="rstudio-pm"
      LICENSE_MANAGER_INSTALL_BIN="rstudio-pm/bin"
      ;;
   *) PRODUCT=""
      ;;
esac

# configure container-specific values
case "$IMAGE_SHORT" in
   xenial)
      CONTAINER_OS="xenial"
      CONTAINER_ARCH="x86_64"
      ;;
   bionic)
      CONTAINER_OS="bionic"
      CONTAINER_ARCH="x86_64"
      ;;
   centos7)
      CONTAINER_OS="centos7"
      CONTAINER_ARCH="x86_64"
      ;;
   rhel8)
      CONTAINER_OS="rhel8"
      CONTAINER_ARCH="x86_64"
      ;;
   opensuse)
      CONTAINER_OS="opensuse"
      CONTAINER_ARCH="x86_64"
      ;;
   opensuse15)
      CONTAINER_OS="opensuse15"
      CONTAINER_ARCH="x86_64"
      ;;
   debian9)
      CONTAINER_OS="debian9"
      CONTAINER_ARCH="x86_64"
      ;;
   debian10)
      CONTAINER_OS="debian10"
      CONTAINER_ARCH="x86_64"
      ;;
   *) IMAGE_SHORT=""
      ;;
esac

IMAGE="${CONTAINER_OS}-${CONTAINER_ARCH}"

# print usage if no argument or wrong product supplied
if [ -z "$IMAGE_SHORT" ] || [ -z "$PRODUCT" ]; then
    echo -e "Compiles RStudio Monitor inside a Docker container."
    echo -e "Usage: docker-compile-monitor.sh distro-name product-name [version] [variant]\n"
    echo -e "Valid distros (all are x86_64):\n"
    echo -e "bionic"
    echo -e "xenial"
    echo -e "centos7"
    echo -e "rhel8"
    echo -e "opensuse"
    echo -e "opensuse15"
    echo -e "debian9"
    echo -e "debian10"
    echo -e "\nValid products:\n"
    echo -e "connect"
    echo -e "shiny-server"
    echo -e "rstudio-pm"
    exit 1
fi

# check to see if there's already a built image
IMAGEID=`docker images $REPO:$IMAGE --format "{{.ID}}"`
if [ -z "$IMAGEID" ]; then
    echo "No image found for $REPO:$IMAGE."
else
    echo "Found image $IMAGEID for $REPO:$IMAGE."
fi

# get build arg env vars, if any
if [ ! -z "${DOCKER_GITHUB_LOGIN}" ]; then
   BUILD_ARGS="--build-arg GITHUB_LOGIN=${DOCKER_GITHUB_LOGIN}"
fi

# rebuild the image if necessary
docker build --tag "$REPO:$IMAGE" --file "monitor/docker/Dockerfile.$IMAGE" $BUILD_ARGS .

if [ -n "$VERSION" ]; then 
    SPLIT=(${VERSION//\./ })
    PATCH="${SPLIT[2]}"
    # determine major and minor versions
    ENV="RSTUDIO_VERSION_MAJOR=${SPLIT[0]} RSTUDIO_VERSION_MINOR=${SPLIT[1]}"

    # supply suffix if embedded in patch
    if [[ $PATCH == *"-"* ]]; then
        PATCH=(${PATCH//-/ })
        ENV="$ENV RSTUDIO_VERSION_PATCH=${PATCH[0]} RSTUDIO_VERSION_SUFFIX=${PATCH[1]}"
    else
        ENV="$ENV RSTUDIO_VERSION_PATCH=$PATCH"
    fi
else
    ENV="RSTUDIO_VERSION_MAJOR=9 RSTUDIO_VERSION_MINOR=99 RSTUDIO_VERSION_PATCH=9"
fi

# add product flags
ENV="$ENV LIMELM_VERSION_GUID=${LIMELM_VERSION_GUID}"
ENV="$ENV LICENSE_MANAGER_VERIFY_CONFIG=${LICENSE_MANAGER_VERIFY_CONFIG}"
ENV="$ENV LICENSE_MANAGER_USER_VERIFY_CONFIG=${LICENSE_MANAGER_USER_VERIFY_CONFIG}"
ENV="$ENV LICENSE_MANAGER_INSTALL_BIN=${LICENSE_MANAGER_INSTALL_BIN}"
ENV="$ENV LICENSE_MANAGER_DEFAULT_PORT=${LICENSE_MANAGER_DEFAULT_PORT}"

# set up build flags
ENV="$ENV GIT_COMMIT=$(git rev-parse HEAD)"
ENV="$ENV BUILD_ID=local"

# if we have an nproc command, use it to infer make parallelism
if hash nproc 2>/dev/null; then
    # linux
    ENV="$ENV MAKEFLAGS=-j$(nproc --all)"
fi

# forward build type if set
if [ ! -z "$CMAKE_BUILD_TYPE" ]; then
    ENV="$ENV CMAKE_BUILD_TYPE=$CMAKE_BUILD_TYPE"
fi

# adjust folder path when building debug
if [ "$CMAKE_BUILD_TYPE" = "Debug" ]; then
    FLAVOR_SUFFIX="-Debug"
fi

# remove previous image if it exists
CONTAINER_ID="build-$REPO-$IMAGE"
echo "Cleaning up container $CONTAINER_ID if it exists..."
docker rm "$CONTAINER_ID" || true

# run compile step
docker run --name "$CONTAINER_ID" -v "$(pwd):/src" "$REPO:$IMAGE" bash -c "cd /src/package/linux && $ENV /src/package/linux/make-monitor-package ${PRODUCT} ${CONTAINER_OS} clean $VARIANT"

# stop the container
docker stop "$CONTAINER_ID"
echo "Container image saved in $CONTAINER_ID."

