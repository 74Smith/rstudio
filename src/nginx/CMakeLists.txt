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
set(NGINX_NAME rserver-nginx)
set(NGINX_SCOPE ${RSTUDIO_SCOPE}/${NGINX_NAME})
if(RSTUDIO_DEVELOPMENT)
   set(NGINX_PID_DIR ${CMAKE_CURRENT_BINARY_DIR}/run)
   file(MAKE_DIRECTORY ${NGINX_PID_DIR}/${RSTUDIO_SCOPE})

   set(NGINX_LOCK_DIR ${CMAKE_CURRENT_BINARY_DIR}/lock)
   file(MAKE_DIRECTORY ${NGINX_LOCK_DIR}/${RSTUDIO_SCOPE})

   set(NGINX_CONF_PATH ${CMAKE_CURRENT_SOURCE_DIR}/conf/nginx-dev.conf)
   set(NGINX_LOG_DIR ${CMAKE_CURRENT_BINARY_DIR})

   set(NGINX_BODY_TEMP_DIR ${CMAKE_CURRENT_BINARY_DIR}/body)
   file(MAKE_DIRECTORY ${NGINX_BODY_TEMP_DIR})

   set(NGINX_PROXY_TEMP_DIR ${CMAKE_CURRENT_BINARY_DIR}/proxy)
   file(MAKE_DIRECTORY ${NGINX_PROXY_TEMP_DIR})
else()
   set(NGINX_PID_DIR /var/run)
   file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/run/${RSTUDIO_SCOPE})

   set(NGINX_LOCK_DIR /var/lock)
   file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/lock/${RSTUDIO_SCOPE})

   set(NGINX_CONF_PATH /var/lib/${NGINX_SCOPE}/conf/nginx.conf)
   file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/lib/${NGINX_SCOPE}/conf)

   set(NGINX_LOG_DIR /var/log/${NGINX_SCOPE})
   file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/log/${NGINX_SCOPE})

   set(NGINX_BODY_TEMP_DIR /var/lib/${NGINX_SCOPE}/body)
   file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/lib/${NGINX_SCOPE}/body)

   set(NGINX_PROXY_TEMP_DIR /var/lib/${NGINX_SCOPE}/proxy)
   file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/lib/${NGINX_SCOPE}/proxy)
endif()


include(ExternalProject)
set(NGINX_RELEASE nginx-1.2.8)
ExternalProject_Add(
   ${NGINX_RELEASE}
   URL ${RSTUDIO_DEPENDENCIES_DIR}/common/overlay/nginx/${NGINX_RELEASE}.tar.gz
   DOWNLOAD_DIR download
   SOURCE_DIR build
   BUILD_IN_SOURCE 1
   CONFIGURE_COMMAND ./configure
      --pid-path=${NGINX_PID_DIR}/${NGINX_SCOPE}.pid
      --lock-path=${NGINX_LOCK_DIR}/${NGINX_SCOPE}.lock
      --conf-path=${NGINX_CONF_PATH}
      --http-log-path=${NGINX_LOG_DIR}/access.log
      --error-log-path=${NGINX_LOG_DIR}/error.log
      --http-client-body-temp-path=${NGINX_BODY_TEMP_DIR}
      --http-proxy-temp-path=${NGINX_PROXY_TEMP_DIR}
      --with-http_ssl_module
      --with-http_stub_status_module
      --without-http_fastcgi_module
      --without-http_uwsgi_module
      --without-http_scgi_module
   INSTALL_COMMAND ""
)


install(PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/build/objs/nginx"
                  DESTINATION ${RSTUDIO_INSTALL_BIN}
                  RENAME ${NGINX_NAME})

install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/conf
        DESTINATION ${RSTUDIO_INSTALL_SUPPORTING}/resources/nginx
        PATTERN *-dev.* EXCLUDE)

install(DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/run/${RSTUDIO_SCOPE}
        DESTINATION /var/run)

install(DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/lock/${RSTUDIO_SCOPE}
        DESTINATION /var/lock)

install(DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/log/${RSTUDIO_SCOPE}
        DESTINATION /var/log)

install(DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/lib/${RSTUDIO_SCOPE}
        DESTINATION /var/lib)




