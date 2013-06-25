#
# CMakeLists.txt
#
# Copyright (C) 2009-11 by RStudio, Inc.
#
# Unless you have received this program directly from RStudio pursuant
# to the terms of a commercial license agreement with RStudio, then
# this program is licensed to you under the terms of version 3 of the
# GNU Affero General Public License. This program is distributed WITHOUT
# ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
# MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
# AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
#
#

project(RRDTOOL)

# external project module
include(ExternalProject)

set(RRDTOOL_RELEASE rrdtool-1.4.8)
set(RRDTOOL_PREFIX ${CMAKE_CURRENT_BINARY_DIR}/rrdtool)

ExternalProject_Add(
   ${RRDTOOL_RELEASE}
   URL ${RSTUDIO_DEPENDENCIES_DIR}/common/overlay/${RRDTOOL_RELEASE}.tar.gz
   DOWNLOAD_DIR download
   SOURCE_DIR build
   BUILD_IN_SOURCE 1
   CONFIGURE_COMMAND  export CFLAGS=-w &&
                      ./configure
                          --prefix=${RRDTOOL_PREFIX}
                          --enable-shared=no
                          --disable-rrdcgi
                          --disable-perl
                          --disable-ruby
                          --disable-lua
                          --disable-tcl
                          --disable-python
)

install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/rrdtool"
        USE_SOURCE_PERMISSIONS
        DESTINATION ${RSTUDIO_INSTALL_SUPPORTING})

