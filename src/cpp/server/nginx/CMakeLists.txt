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


# development configuration
set(RSTUDIO_SCOPE rstudio-server)
set(NGINX_NAME rserver-http)
if(RSTUDIO_DEVELOPMENT OR RSTUDIO_RUN_IN_PLACE)
   set(NGINX_PID_DIR ${CMAKE_CURRENT_BINARY_DIR}/run)
   file(MAKE_DIRECTORY ${NGINX_PID_DIR})

   set(NGINX_LOCK_DIR ${CMAKE_CURRENT_BINARY_DIR}/lock)
   file(MAKE_DIRECTORY ${NGINX_LOCK_DIR})

   set(NGINX_CONF_DIR ${CMAKE_CURRENT_BINARY_DIR}/conf)
   file(MAKE_DIRECTORY ${NGINX_CONF_DIR})
   set(NGINX_CONF_PATH ${NGINX_CONF_DIR}/${NGINX_NAME}.conf)
   set(NGINX_LOG_DIR /tmp)

   set(NGINX_BODY_TEMP_DIR ${CMAKE_CURRENT_BINARY_DIR}/body)
   file(MAKE_DIRECTORY ${NGINX_BODY_TEMP_DIR})

   set(NGINX_PROXY_TEMP_DIR ${CMAKE_CURRENT_BINARY_DIR}/proxy)
   file(MAKE_DIRECTORY ${NGINX_PROXY_TEMP_DIR})
else()
   set(NGINX_PID_DIR /var/run/${RSTUDIO_SCOPE})
   set(NGINX_LOCK_DIR /var/lock/${RSTUDIO_SCOPE})
   set(NGINX_LOG_DIR /var/log/${RSTUDIO_SCOPE})
   set(NGINX_CONF_DIR /var/lib/${RSTUDIO_SCOPE}/conf)
   set(NGINX_CONF_PATH ${NGINX_CONF_DIR}/${NGINX_NAME}.conf)
   set(NGINX_BODY_TEMP_DIR /var/lib/${RSTUDIO_SCOPE}/body)
   set(NGINX_PROXY_TEMP_DIR /var/lib/${RSTUDIO_SCOPE}/proxy)
endif()

# configure conf files so they show up in the src tree
file(GLOB NGINX_CONF_FILES ${CMAKE_CURRENT_SOURCE_DIR}/conf/*)
foreach(NGINX_CONF_FILE ${NGINX_CONF_FILES})
   configure_file(${NGINX_CONF_FILE} conf-configured COPYONLY)
endforeach()

# extra os specific configure options
if(APPLE)
   set(OS_NGINX_CONFIG "--with-pcre=${RSTUDIO_DEPENDENCIES_DIR}/common/overlay/pcre-8.32")
else()
   set(OS_NGINX_CONFIG "")
endif()


# external project module
include(ExternalProject)

set(NGINX_RELEASE nginx-1.4.1)
if(NOT APPLE)
   set(NGINX_CC_OPT "-Wformat -Wformat-security -Wp,-D_FORTIFY_SOURCE=2 -fstack-protector --param ssp-buffer-size=4 -pie -fPIE")
   set(NGINX_LD_OPT "-Wl,-z,relro,-z,now")
endif()
ExternalProject_Add(
   ${NGINX_RELEASE}
   URL ${RSTUDIO_DEPENDENCIES_DIR}/common/overlay/nginx/${NGINX_RELEASE}.tar.gz
   DOWNLOAD_DIR download
   SOURCE_DIR build
   BUILD_IN_SOURCE 1
   CONFIGURE_COMMAND ./configure
                         --with-cc-opt=${NGINX_CC_OPT}
                         --with-ld-opt=${NGINX_LD_OPT}
                         --sbin-path=${NGINX_NAME}
                         --pid-path=${NGINX_PID_DIR}/${NGINX_NAME}.pid
                         --lock-path=${NGINX_LOCK_DIR}/${NGINX_NAME}.lock
                         --conf-path=${NGINX_CONF_PATH}
                         --http-log-path=${NGINX_LOG_DIR}/${NGINX_NAME}-access.log
                         --error-log-path=${NGINX_LOG_DIR}/${NGINX_NAME}-error.log
                         --http-client-body-temp-path=${NGINX_BODY_TEMP_DIR}
                         --http-proxy-temp-path=${NGINX_PROXY_TEMP_DIR}
                         --with-http_ssl_module
                         --with-http_spdy_module
                         --with-http_stub_status_module
                         ${OS_NGINX_CONFIG}
                         --without-http_ssi_module
                         --without-http_auth_basic_module
                         --without-http_autoindex_module
                         --without-http_geo_module
                         --without-http_split_clients_module
                         --without-http_browser_module
                         --without-http_fastcgi_module
                         --without-http_uwsgi_module
                         --without-http_scgi_module
   BUILD_COMMAND make
   INSTALL_COMMAND ""
)

install(PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/build/objs/nginx"
                  DESTINATION ${RSTUDIO_INSTALL_BIN}
                  RENAME ${NGINX_NAME})

install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/conf
        DESTINATION ${RSTUDIO_INSTALL_SUPPORTING})

