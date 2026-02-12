#
# CMakeLists.txt
#
# Copyright (C) 2026 by Posit Software, PBC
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
project(UPGRADE_CLI)

set(UPGRADE_BIN "upgrade-cli")

# Display-friendly directory.
file(RELATIVE_PATH UPGRADE_RELDIR ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})

file(GLOB_RECURSE UPGRADE_SOURCES
     "${CMAKE_CURRENT_SOURCE_DIR}/*.go")
list(APPEND UPGRADE_SOURCES
     "${CMAKE_CURRENT_SOURCE_DIR}/go.mod"
     "${CMAKE_CURRENT_SOURCE_DIR}/go.sum")

add_custom_command(
   COMMENT "Building Go executable ${UPGRADE_RELDIR}/${UPGRADE_BIN}"
   OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${UPGRADE_BIN}
   DEPENDS ${UPGRADE_SOURCES}
   WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${GO_PATH}:$ENV{PATH}" CGO_ENABLED=0
      ${GO} build
      -ldflags "-s -w"
      -trimpath -buildmode=pie
      -o "${CMAKE_CURRENT_BINARY_DIR}/${UPGRADE_BIN}"
   VERBATIM)

add_custom_target(upgrade ALL DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/${UPGRADE_BIN})

add_custom_target(upgrade-cli-tests
   COMMENT "Running Go tests for ${UPGRADE_RELDIR}"
   WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${GO_PATH}:$ENV{PATH}" CGO_ENABLED=0
      ${GO} test -cover -v ./...)

add_dependencies(go-test upgrade-cli-tests)

install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${UPGRADE_BIN}
        DESTINATION ${RSTUDIO_INSTALL_BIN})
