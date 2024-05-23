#
# CMakeLists.txt
#
# Copyright (C) 2023 by Posit Software, PBC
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
project(USER_SERVICE)

include("${CMAKE_CURRENT_SOURCE_DIR}/../../../cmake/globals.cmake")

# defines GO and GO_PATH
include("${CMAKE_CURRENT_LIST_DIR}/../CMakeGoTools.txt")

# ensure go is on the path
set(MODIFIED_PATH "${GO_PATH}:$ENV{PATH}")
set(USER_SERVICE_NAME workbench-user-service)

add_custom_target(${USER_SERVICE_NAME} ALL)

set(GO_LDFLAGS "")

# strip down binary only if CMAKE_BUILD_TYPE is NOT "Debug" or "RelWithDebInfo"
if(NOT CMAKE_BUILD_TYPE MATCHES "Debug|RelWithDebInfo")
  set(GO_LDFLAGS "-s -w")
endif()

set(GO_BUILD_ARGS "-v" "-trimpath" "-buildmode=pie" "-o" "${CMAKE_CURRENT_BINARY_DIR}/workbench-user-service")

add_custom_command(
   TARGET workbench-user-service 
   WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${MODIFIED_PATH}" CGO_ENABLED=1
      ${GO}
      "build"
      -ldflags "${GO_LDFLAGS}"
      ${GO_BUILD_ARGS}
   VERBATIM)
 
add_custom_target(${USER_SERVICE_NAME}-clean
      COMMAND ${GO} clean
      WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
      )

add_custom_target(${USER_SERVICE_NAME}-test
      COMMAND ${GO} test -v ./...
      WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
      )

add_custom_target(${USER_SERVICE_NAME}-bench
      COMMAND ${GO} test -v -p 1 ./... -check.bmem -check.b
      WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
      )

# Copy the SQL schema into the Go source tree so it can be used for unit tests.
# (go:embed does not support bundling files outside of the source tree at time
# of writing.)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/../../cpp/server/db/CreateTables.sqlite"
               "${CMAKE_CURRENT_SOURCE_DIR}/store/CreateTables.sqlite"
               COPYONLY)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/../../cpp/server/db/CreateTables.postgresql"
               "${CMAKE_CURRENT_SOURCE_DIR}/store/CreateTables.postgresql"
               COPYONLY)

# installation rules
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/workbench-user-service 
        DESTINATION ${RSTUDIO_INSTALL_BIN})

