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
# name is connect, shiny-server, rstudio-pm, workbench-azureml, or workbench-gcpw
# and the version is the number to assign to the resulting build.
#
# For example:
# 
#     docker-compile-monitor.sh rhel9 jammy 2024.11.0-dev+1
#
# will produce an archive of RStudio Monitor from the jammy container, 
# with build version 2024.11.0-dev+1, in your package/linux/ directory.
#
# For convenience, this script will build the required image if it doesn't
# exist, but for efficiency, this script does not attempt rebuild the image if
# it's already built. If you're iterating on the Dockerfiles themselves, you'll
# want to use "docker build" directly until you're happy with the
# configuration, then use this script to test a build under the new config.
#
# By default, the script will build packages that match the architecture of the
# host machine -- i.e. you will get AMD64 builds or ARM64 builds depending on 
# your processor's architecture. To force a mismatch, set the environment 
# variable CONTAINER_ARCH to "amd64" or "arm64".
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
cd "$(dirname "${BASH_SOURCE[0]}")/.."
REPO=monitor

# configure product-specific values
case "$PRODUCT" in
   connect)
      LIMELM_VERSION_GUID="26cdb53e54884bf5e320f6.80122402"
      LIMELM_STAGING_VERSION_GUID="hrmghg6jqmj4kdcjkinescr2w6xtbkq"
      LICENSE_MANAGER_DEFAULT_PORT="8999"
      LICENSE_MANAGER_VERIFY_CONFIG="/var/lib/rstudio-connect/verify"
      LICENSE_MANAGER_USER_VERIFY_CONFIG="rstudio-connect"
      LICENSE_MANAGER_INSTALL_BIN="rstudio-connect/bin"
      ;;
   positron)
      LIMELM_VERSION_GUID="5kidauxyhxixw3zxs5bkbh5quwuac4y"
      LIMELM_STAGING_VERSION_GUID="wcggg2vom3vx5xyuppjenmo5fbfoqia"
      LICENSE_MANAGER_DEFAULT_PORT="8787"
      LICENSE_MANAGER_VERIFY_CONFIG="/var/lib/positron/verify"
      LICENSE_MANAGER_USER_VERIFY_CONFIG="positron"
      LICENSE_MANAGER_INSTALL_BIN="positron/bin"
      ;;
   shiny-server)
      LIMELM_VERSION_GUID="296230ab521f71bda38644.77765835"
      LIMELM_STAGING_VERSION_GUID="orjzvcspmbhwr7ih2q3jenxxocfnm5q"
      LICENSE_MANAGER_DEFAULT_PORT="8979"
      LICENSE_MANAGER_VERIFY_CONFIG="/var/lib/shiny-server/verify"
      LICENSE_MANAGER_USER_VERIFY_CONFIG="shiny-server"
      LICENSE_MANAGER_INSTALL_BIN="shiny-server/bin"
      ;;
   rstudio-pm)
      LIMELM_VERSION_GUID="c377c155981f38032a617.51222781"
      LIMELM_STAGING_VERSION_GUID="bhd3t74wkivkivr3bar3shv7xjba3my"
      LICENSE_MANAGER_DEFAULT_PORT="8969"
      LICENSE_MANAGER_VERIFY_CONFIG="/var/lib/rstudio-pm/verify"
      LICENSE_MANAGER_USER_VERIFY_CONFIG="rstudio-pm"
      LICENSE_MANAGER_INSTALL_BIN="rstudio-pm/bin"
      ;;
   workbench-azureml)
      LIMELM_VERSION_GUID="6kjigr6bzedlrewo7rhettpzuvwcg6y"
      LIMELM_STAGING_VERSION_GUID="ngy735s5zczacmhwlfirkj66ops36gy"
      LICENSE_MANAGER_DEFAULT_PORT="8959"
      LICENSE_MANAGER_VERIFY_CONFIG="/var/lib/rstudio-workbench/verify"
      LICENSE_MANAGER_USER_VERIFY_CONFIG="rstudio-workbench"
      LICENSE_MANAGER_INSTALL_BIN="rstudio-workbench/bin"
      ;;
   workbench-gcpw)
      LIMELM_VERSION_GUID="vdfcnzvnyyqu4cp3vrd4rvqihyitnty"
      LIMELM_STAGING_VERSION_GUID="edqekmr72znz4fjmoq7za5m7xdobati"
      LICENSE_MANAGER_DEFAULT_PORT="8949"
      LICENSE_MANAGER_VERIFY_CONFIG="/var/lib/rstudio-workbench/verify"
      LICENSE_MANAGER_USER_VERIFY_CONFIG="rstudio-workbench"
      LICENSE_MANAGER_INSTALL_BIN="rstudio-workbench/bin"
      ;;
   *) PRODUCT=""
      ;;
esac

# set container architecture from system architecture (if unspecified)
SYSTEM_ARCH=$(uname -m)
if [ -z "$CONTAINER_ARCH" ]; then
   if [ "$SYSTEM_ARCH" = "aarch64" ] || [ "$SYSTEM_ARCH" = "arm64" ]; then
      CONTAINER_ARCH="arm64"
   else
      CONTAINER_ARCH="amd64"
   fi
else
   echo "Building package for ${CONTAINER_ARCH} (system architecture is ${SYSTEM_ARCH})"
fi

# configure container-specific values
case "$IMAGE_SHORT" in
   focal)
      CONTAINER_OS="focal"
      ;;
   jammy)
      CONTAINER_OS="jammy"
      ;;
   rhel8)
      CONTAINER_OS="rhel8"
      ;;
   rhel9)
      CONTAINER_OS="rhel9"
      ;;
   rhel10)
      CONTAINER_OS="rhel10"
      ;;
   fedora36)
      CONTAINER_OS="fedora36"
      ;;
   opensuse15)
      CONTAINER_OS="opensuse15"
      ;;
   *) IMAGE_SHORT=""
      ;;
esac

IMAGE="${CONTAINER_OS}-${CONTAINER_ARCH}"

# print usage if no argument or wrong product supplied
if [ -z "$IMAGE_SHORT" ] || [ -z "$PRODUCT" ]; then
    echo -e "Compiles RStudio Monitor inside a Docker container."
    echo -e "Usage: docker-compile-monitor.sh distro-name product-name [version] [variant]\n"
    echo -e "Valid distros:\n"
    echo -e "jammy"
    echo -e "fedora36"
    echo -e "rhel8"
    echo -e "rhel9"
    echo -e "rhel10"
    echo -e "opensuse15"
    echo -e "\nValid products:\n"
    echo -e "connect"
    echo -e "shiny-server"
    echo -e "rstudio-pm"
    echo -e "workbench-azureml"
    echo -e "workbench-gcpw"
    echo -e "\nUse the CONTAINER_ARCH environment variable to override processor architecture (amd64 or arm64)."
    echo -e "Use the REBUILD=t environment variable to avoid rebuilding from clean after an initial build."
    exit 1
fi

# check to see if there's already a built image
IMAGEID=$(docker images $REPO:"$IMAGE" --format "{{.ID}}")
if [ -z "$IMAGEID" ]; then
    echo "No image found for $REPO:$IMAGE."
else
    echo "Found image $IMAGEID for $REPO:$IMAGE."
fi

# add architecture to build arguments
BUILD_ARGS="--build-arg ARCH=${CONTAINER_ARCH}"

# get build arg env vars, if any
if [ ! -z "${DOCKER_GITHUB_LOGIN}" ]; then
   BUILD_ARGS="${BUILD_ARGS} GITHUB_LOGIN=${DOCKER_GITHUB_LOGIN}"
fi

# rebuild the image if necessary
docker build --tag "$REPO:$IMAGE" --file "docker/jenkins/Dockerfile.$CONTAINER_OS" ${BUILD_ARGS} .

if [ -n "$VERSION" ]; then
    SPLIT=(${VERSION//[-+]/ })
    FIRST_HALF=(${SPLIT[0]//\./ })

    # determine major and minor versions
    ENV="RSTUDIO_VERSION_MAJOR=${FIRST_HALF[0]} RSTUDIO_VERSION_MINOR=${FIRST_HALF[1]} RSTUDIO_VERSION_PATCH=${FIRST_HALF[2]}"

    # supply suffix
    if [[ ${#SPLIT[@]} -gt 2 ]]; then
        ENV="$ENV RSTUDIO_VERSION_SUFFIX=-${SPLIT[1]}+${SPLIT[2]}"
    else
        ENV="$ENV RSTUDIO_VERSION_SUFFIX=+${SPLIT[1]}"
    fi
else
    ENV="RSTUDIO_VERSION_MAJOR=2024 RSTUDIO_VERSION_MINOR=11 RSTUDIO_VERSION_PATCH=0 RSTUDIO_VERSION_SUFFIX=-dev+1"
fi

# add product flags
ENV="$ENV LIMELM_VERSION_GUID=${LIMELM_VERSION_GUID}"
ENV="$ENV LIMELM_STAGING_VERSION_GUID=${LIMELM_STAGING_VERSION_GUID}"
ENV="$ENV LICENSE_MANAGER_VERIFY_CONFIG=${LICENSE_MANAGER_VERIFY_CONFIG}"
ENV="$ENV LICENSE_MANAGER_USER_VERIFY_CONFIG=${LICENSE_MANAGER_USER_VERIFY_CONFIG}"
ENV="$ENV LICENSE_MANAGER_INSTALL_BIN=${LICENSE_MANAGER_INSTALL_BIN}"
ENV="$ENV LICENSE_MANAGER_DEFAULT_PORT=${LICENSE_MANAGER_DEFAULT_PORT}"

# set up build flags
ENV="$ENV GIT_COMMIT=$(git rev-parse HEAD)"
ENV="$ENV BUILD_ID=local"

# if we have an nproc command, use it to infer make parallelism
# infer make parallelism
if [ "$(uname)" = "Darwin" ]; then
    # macos; Docker for Mac defaults to half of host's cores
    JVALUE=$(( $(sysctl -n hw.ncpu) / 2 ))
    ENV="$ENV MAKEFLAGS=-j${JVALUE}"
elif hash nproc 2>/dev/null; then
    # linux
    ENV="$ENV MAKEFLAGS=-j$(nproc --all)"
fi

# forward build type if set
if [ ! -z "$CMAKE_BUILD_TYPE" ]; then
    ENV="$ENV CMAKE_BUILD_TYPE=$CMAKE_BUILD_TYPE"
fi

if [ ! -z "$REBUILD" ]; then
    ENV="$ENV REBUILD=$REBUILD"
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

