#
# CMakeLists.txt
#
# Copyright (C) 2024 by Posit Software, PBC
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
project(INSPECTION_CLI)

set(INSPECTION_BIN "inspection-cli")

# Display-friendly directory.
file(RELATIVE_PATH INSPECTION_RELDIR ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})

file(GLOB_RECURSE INSPECTION_SOURCES
     "${CMAKE_CURRENT_SOURCE_DIR}/*.go")
list(APPEND INSPECTION_SOURCES
     "${CMAKE_CURRENT_SOURCE_DIR}/go.mod"
     "${CMAKE_CURRENT_SOURCE_DIR}/go.sum")

add_custom_command(
   COMMENT "Building Go executable ${INSPECTION_RELDIR}/${INSPECTION_BIN}"
   OUTPUT ${INSPECTION_BIN}
   DEPENDS ${INSPECTION_SOURCES}
   WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${GO_PATH}:$ENV{PATH}" CGO_ENABLED=0
      ${GO} build
      -ldflags "-s -w"
      -trimpath -buildmode=pie
      -o "${CMAKE_CURRENT_BINARY_DIR}/${INSPECTION_BIN}"
   VERBATIM)

add_custom_target(inspection ALL DEPENDS ${INSPECTION_BIN})

add_custom_target(inspection-tests
   COMMENT "Running Go tests for ${INSPECTION_RELDIR}"
   WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${GO_PATH}:$ENV{PATH}" CGO_ENABLED=0
      ${GO} test -cover -v ./...)

add_dependencies(go-test inspection-tests)

install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${INSPECTION_BIN}
        DESTINATION ${RSTUDIO_INSTALL_BIN})
