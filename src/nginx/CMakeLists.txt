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

if(RSTUDIO_DEVELOPMENT)
  set(NGINX_PREFIX ${CMAKE_CURRENT_BINARY_DIR}/install)
  set(NGINX_INSTALL $(MAKE) install)
else()
  set(NGINX_PREFIX ${CMAKE_INSTALL_PREFIX}/nginx)
  set(NGINX_INSTALL "")
endif()

set(NGINX_RELEASE nginx-1.2.8)
ExternalProject_Add(
   ${NGINX_RELEASE}
   URL ${RSTUDIO_DEPENDENCIES_DIR}/common/nginx/releases/${NGINX_RELEASE}.tar.gz
   DOWNLOAD_DIR download/${NGINX_RELEASE}
   SOURCE_DIR src/${NGINX_RELEASE}
   BUILD_IN_SOURCE 1
   CONFIGURE_COMMAND ./configure
       --prefix=${NGINX_PREFIX}
       --without-http_rewrite_module
   INSTALL_COMMAND ${NGINX_INSTALL}
)





