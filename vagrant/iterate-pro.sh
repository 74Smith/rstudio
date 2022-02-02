#!/usr/bin/env bash

# Stop and uninstall RStudio Server Pro, then build from source
# and reinstall. Execute this from the rstudio-pro/package/linux
# directory. Only supports DEB package format.
#
# Builds "Release" by default; to build another config, set
# CMAKE_BUILD_TYPE first, e.g.:
#
# > CMAKE_BUILD_TYPE=Debug ../../vagrant/iterate-pro.sh

set +e

ARCH=$(dpkg --print-architecture)
if test -z "$CMAKE_BUILD_TYPE"
then
    if test -z "$BUILD_DIR"
    then
        BUILD_DIR=build-Server-DEB
    fi
    OUTPUT_PACKAGE=rstudio-workbench-`date +%Y.%m`.999-dev-999.pro9-${ARCH}*.deb
else
    if test -z "$BUILD_DIR"
    then
        BUILD_DIR=build-Server-DEB-$CMAKE_BUILD_TYPE
    fi
    LOWER_BUILD_TYPE=`echo "$CMAKE_BUILD_TYPE" | sed 's/./\L&/g'`

    OUTPUT_PACKAGE=rstudio-workbench-`date +%Y.%m`.999-dev-999.pro9-${ARCH}-${LOWER_BUILD_TYPE}.deb
fi

RSTUDIO_DEVELOPMENT_BUILD=1 ./make-server-package DEB
if [ $? -ne 0 ]
then
   echo "Bad build"
   exit 1
fi

if test -z "$UPGRADE"
then
    sudo rstudio-server stop 2>/dev/null
    sudo rstudio-launcher stop 2>/dev/null
    sudo apt-get remove -y rstudio-server 2>/dev/null
    sudo rm -rf /usr/lib/rstudio-server
fi
sudo dpkg -i $BUILD_DIR/$OUTPUT_PACKAGE
if test -z "$UPGRADE"
then
    sudo rstudio-server stop
    sudo /usr/lib/rstudio-server/bin/rserver --server-daemonize=0 "$@"
fi
