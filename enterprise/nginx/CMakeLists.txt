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

cmake_minimum_required(VERSION 2.8)
project(NGINX)

include(ExternalProject)


set(NGINX_RELEASE nginx-1.2.8)
ExternalProject_add(
   ${NGINX_RELEASE}
   URL http://nginx.org/download/nginx-1.2.8.tar.gz
   DOWNLOAD_DIR download/${NGINX_RELEASE}
   SOURCE_DIR src/${NGINX_RELEASE}
   BUILD_IN_SOURCE 1
   CONFIGURE_COMMAND ./configure
       --prefix=${CMAKE_CURRENT_BINARY_DIR}/${NGINX_RELEASE}
       --without-http_rewrite_module
)



