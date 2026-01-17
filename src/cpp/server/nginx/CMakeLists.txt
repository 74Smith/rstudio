#
# CMakeLists.txt
#
# Copyright (C) 2022 by RStudio, PBC
#
#
#
cmake_minimum_required(VERSION 3.6.3)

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
   set(NGINX_PID_DIR /var/run)
   set(NGINX_LOCK_DIR /var/lock/${RSTUDIO_SCOPE})
   set(NGINX_LOG_DIR /var/log/rstudio/${RSTUDIO_SCOPE})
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

# add pcre for all platforms
set(OS_NGINX_CONFIG "--with-pcre=${RSTUDIO_DEPENDENCIES_DIR}/common/overlay/pcre2-10.42")

# external project module
include(ExternalProject)

set(NGINX_RELEASE nginx-1.29.1)
if(NOT APPLE)
   set(NGINX_CC_OPT "-Wno-deprecated-declarations -Wformat -Wformat-security -fstack-protector --param ssp-buffer-size=4 -pie -fPIE")
   set(NGINX_LD_OPT "-Wl,-z,relro,-z,now")
else()
   set(NGINX_CC_OPT "-Wno-deprecated-declarations")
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
                           # The pid-path is overridden at runtime to 
                           # point to the server data dir. This functions
                           # as a fallback
                         --pid-path=${NGINX_PID_DIR}/${NGINX_NAME}.pid
                         --lock-path=${NGINX_LOCK_DIR}/${NGINX_NAME}.lock
                         --conf-path=${NGINX_CONF_PATH}
                         --http-log-path=${NGINX_LOG_DIR}/${NGINX_NAME}-access.log
                         --error-log-path=${NGINX_LOG_DIR}/${NGINX_NAME}-error.log
                         --http-client-body-temp-path=${NGINX_BODY_TEMP_DIR}
                         --http-proxy-temp-path=${NGINX_PROXY_TEMP_DIR}
                         --with-http_ssl_module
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

