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


project(NGINX)

include(ExternalProject)

set(NGINX_RELEASE nginx-1.2.8)
ExternalProject_Add(
   ${NGINX_RELEASE}
   URL ${RSTUDIO_DEPENDENCIES_DIR}/common/overlay/nginx/${NGINX_RELEASE}.tar.gz
   DOWNLOAD_DIR download/${NGINX_RELEASE}
   SOURCE_DIR src/${NGINX_RELEASE}
   BUILD_IN_SOURCE 1
   CONFIGURE_COMMAND ./configure
   INSTALL_COMMAND ""
)

install(PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/src/${NGINX_RELEASE}/objs/nginx"
                  DESTINATION ${RSTUDIO_INSTALL_BIN}
                  RENAME rserver-nginx)





