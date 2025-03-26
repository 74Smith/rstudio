#
# CMakeLists.txt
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

cmake_minimum_required(VERSION 3.4.3)
project(WORKBENCH_ADMIN)

include("${CMAKE_CURRENT_SOURCE_DIR}/../../../cmake/globals.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/../../node/CMakeNodeTools.txt")

# Skip building on Amazon Linux 2
if(IS_AL2)
  message(STATUS "Skipping go admin_ui on Amazon Linux 2")
  # Create an empty target to satisfy any dependencies
  add_custom_target(workbench-admin)
  return()
endif()

# ensure go, npm, etc. are on the path
set(MODIFIED_PATH "${GO_PATH}:${NODEJS_PATH}:${NPM_PATH}:$ENV{PATH}")
set(WORKBENCH_ADMIN_NAME workbench-admin)

add_custom_target(${WORKBENCH_ADMIN_NAME} ALL)

set(GO_LDFLAGS "")

# strip down binary only if CMAKE_BUILD_TYPE is NOT "Debug" or "RelWithDebInfo"
if(NOT CMAKE_BUILD_TYPE MATCHES "Debug|RelWithDebInfo")
  set(GO_LDFLAGS "-s -w")
endif()

set(GO_BUILD_ARGS "-v" "-trimpath" "-buildmode=pie" "-o" "${CMAKE_CURRENT_BINARY_DIR}/${WORKBENCH_ADMIN_NAME}")

set(WWW_ADMIN_UI_RESOURCE_ROOT ${CMAKE_CURRENT_BINARY_DIR}/www-admin-ui)
set(WORKBENCH_ADMIN_UI_PATH_PREFIX "/config" CACHE STRING "Prefix for the admin UI path" FORCE)
set(WORKBENCH_CONFIG_API_PATH_PREFIX "/api/config" CACHE STRING "Prefix for the config API path" FORCE)
set(WORKBENCH_CONFIG_API_VERSION "v1" CACHE STRING "Version for the config API path" FORCE)

set(WORKBENCH_CONFIG_UI_BUILD_ARGS "")
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
   set(WORKBENCH_CONFIG_UI_BUILD_ARGS "--sourcemap")
endif() 

# Add path prefix to Go ldflags as a build-time constant
set(GO_LDFLAGS "${GO_LDFLAGS} -X 'github.com/rstudio/rstudio-pro/src/go/admin_ui/server.AdminUiPathPrefix=${WORKBENCH_ADMIN_UI_PATH_PREFIX}'")
set(GO_LDFLAGS "${GO_LDFLAGS} -X 'github.com/rstudio/rstudio-pro/src/go/admin_ui/server.ConfigApiPathPrefix=${WORKBENCH_CONFIG_API_PATH_PREFIX}'")
set(GO_LDFLAGS "${GO_LDFLAGS} -X 'github.com/rstudio/rstudio-pro/src/go/admin_ui/server.ConfigApiVersion=${WORKBENCH_CONFIG_API_VERSION}'")

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/web/.env.production.in ${CMAKE_CURRENT_SOURCE_DIR}/web/.env.production)

add_custom_command(
   TARGET ${WORKBENCH_ADMIN_NAME}
   PRE_BUILD
   WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/web"
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${MODIFIED_PATH}"
      ${NPM}
      install
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${MODIFIED_PATH}"
      ${NPM}
      run
      build
      --
      --outDir "${WWW_ADMIN_UI_RESOURCE_ROOT}/${WORKBENCH_ADMIN_UI_PATH_PREFIX}"
      --base "${WORKBENCH_ADMIN_UI_PATH_PREFIX}"
      ${WORKBENCH_CONFIG_UI_BUILD_ARGS}
      --emptyOutDir
      VERBATIM
   )

add_custom_command(
   TARGET ${WORKBENCH_ADMIN_NAME}
   WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${MODIFIED_PATH}" CGO_ENABLED=1
      ${GO}
      "build"
      -ldflags "${GO_LDFLAGS}"
      ${GO_BUILD_ARGS}
   VERBATIM)

add_custom_command(
   TARGET ${WORKBENCH_ADMIN_NAME}
   POST_BUILD
   WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
   COMMAND "${CMAKE_CURRENT_BINARY_DIR}/${WORKBENCH_ADMIN_NAME}"
      --check
   VERBATIM)

add_custom_target(${WORKBENCH_ADMIN_NAME}-clean
      COMMAND ${GO} clean
      WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
      )

add_custom_target(${WORKBENCH_ADMIN_NAME}-test
      COMMAND ${GO} test -v ./...
      WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
      )
add_dependencies(go-test ${WORKBENCH_ADMIN_NAME}-test)

add_custom_target(${WORKBENCH_ADMIN_NAME}-bench
      COMMAND ${GO} test -v -p 1 ./... -check.bmem -check.b
      WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
      )

# installation rules
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${WORKBENCH_ADMIN_NAME}
        DESTINATION ${RSTUDIO_INSTALL_BIN})
install(DIRECTORY ${WWW_ADMIN_UI_RESOURCE_ROOT}
        DESTINATION ${RSTUDIO_INSTALL_SUPPORTING})
