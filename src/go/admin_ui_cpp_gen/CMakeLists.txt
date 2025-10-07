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

cmake_minimum_required(VERSION 3.4.3)
project(ADMIN_UI_CPP_GEN)

# ensure go is on the path
set(MODIFIED_PATH "${GO_PATH}:$ENV{PATH}")
set(ADMIN_UI_CPP_GEN_NAME admin-ui-cpp-gen)

# Create a custom target for the Go generator
add_custom_target(${ADMIN_UI_CPP_GEN_NAME} ALL)

set(GO_BUILD_ARGS "-v" "-trimpath" "-o" "${CMAKE_CURRENT_BINARY_DIR}/${ADMIN_UI_CPP_GEN_NAME}")

# Build the Go generator
add_custom_command(
   TARGET ${ADMIN_UI_CPP_GEN_NAME}
   WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${MODIFIED_PATH}" CGO_ENABLED=0
      ${GO}
      "build"
      ${GO_BUILD_ARGS}
   VERBATIM)

# Define output directory for generated C++ files
set(CPP_OUTPUT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../cpp/server/admin_ui")

# Generate the C++ files
add_custom_command(
   TARGET ${ADMIN_UI_CPP_GEN_NAME}
   POST_BUILD
   WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
   COMMAND "${CMAKE_CURRENT_BINARY_DIR}/${ADMIN_UI_CPP_GEN_NAME}"
      "${CPP_OUTPUT_DIR}"
   VERBATIM)

# Create a clean target
add_custom_target(${ADMIN_UI_CPP_GEN_NAME}-clean
      COMMAND ${GO} clean
      WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
      )

# Create a test target
add_custom_target(${ADMIN_UI_CPP_GEN_NAME}-test
      COMMAND ${GO} test -v ./...
      WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
      )
add_dependencies(go-test ${ADMIN_UI_CPP_GEN_NAME}-test)
