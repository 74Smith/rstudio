#!/usr/bin/env bash

#
# overlay.sh -- build code specific to Posit Workbench
#
# Copyright (C) 2025 by Posit Software, PBC
#
# Unless you have received this program directly from Posit Software pursuant
# to the terms of a commercial license agreement with Posit Software, then
# this program is licensed to you under the terms of version 3 of the
# GNU Affero General Public License. This program is distributed WITHOUT
# ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
# MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
# AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
#
#

HELP_TARGETS='One of "Electron", "Server", or "Selinux"'

build-selinux () {
  local OUTPUT_PATH
  cd ${PKG_DIR}/selinux

  if [ "$CLEAN" == "clean" ]; then
    rm -rf CMakeCache.txt CMakeFiles rpmbuild selinux-policy-*.rpm selinux-policy-src
    rm -rf CPack*.cmake workbench.fc postinst postrm Makefile tmp active build final
  fi
  if [ -e $SOURCE_DIR ]; then
    rm -rf $SOURCE_DIR
  fi

  cmake -DCMAKE_INSTALL_PREFIX="/usr/lib/rstudio-server" -DCPACK_PACKAGE_VERSION=$RSTUDIO_VERSION_FULL .
  if ! cpack --verbose --debug -G "$PACKAGE_TARGET"; then
    cat _CPack_Packages/Linux/$PACKAGE_TARGET/PreinstallOutput.log
    exit 1
  fi

  OUTPUT_PATH="${BUILD_DIR}"
  if [ -e $SOURCE_DIR ]; then
    rm -rf $OUTPUT_PATH
  fi
  mkdir -p $OUTPUT_PATH
  ls -d rstudio-workbench-selinux-*
  echo "-> $OUTPUT_PATH/"
  if [ "$PACKAGE_TARGET" == "RPM" ]; then
    mv rstudio-workbench-selinux-*.rpm $OUTPUT_PATH/
  else
    mv rstudio-workbench-selinux-*.deb $OUTPUT_PATH/
  fi
  ls -d $OUTPUT_PATH

  mkdir -p rstudio-workbench-selinux-src
  cp workbench.fc workbench.if workbench.te rstudio-workbench-selinux-src/
  tar czf $OUTPUT_PATH/rstudio-workbench-selinux-src.tar.gz rstudio-workbench-selinux-src
  if [ -n "$RSTUDIO_VERSION_FULL" ]; then
    # Replace + with - to match binary package naming convention
    RSTUDIO_VERSION_FILENAME="${RSTUDIO_VERSION_FULL//+/-}"
    mv $OUTPUT_PATH/rstudio-workbench-selinux-src.tar.gz $OUTPUT_PATH/rstudio-workbench-selinux-$RSTUDIO_VERSION_FILENAME-src.tar.gz
  fi
}

if [ -f "${PKG_DIR}/selinux/CMakeLists.txt" ] && ! command -v zypper > /dev/null; then
  HAS_SELINUX="1"
else
  HAS_SELINUX=""
fi

if [ "$RSTUDIO_TARGET" == "Selinux" ] && [ -n "$HAS_SELINUX" ]
then
  # Build only the SELinux policy package
  build-selinux
  exit 0
fi
