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
project(SUPERVISOR)

set(SUPERVISOR_BIN "pwb-supervisor")
set(SUPERVISOR_SOURCES
    audit.go
    credentials.go
    go.mod
    go.sum
    launchprofile.go
    main.go
    options.go)

# Display-friendly directory.
file(RELATIVE_PATH SUPERVISOR_RELDIR ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})

add_custom_command(
   COMMENT "Building Go executable ${SUPERVISOR_RELDIR}/${SUPERVISOR_BIN}"
   OUTPUT ${SUPERVISOR_BIN}
   DEPENDS ${SUPERVISOR_SOURCES}
   WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${GO_PATH}:$ENV{PATH}" CGO_ENABLED=0
      ${GO} build
      -ldflags "-s -w"
      -trimpath -buildmode=pie
      -o "${CMAKE_CURRENT_BINARY_DIR}/${SUPERVISOR_BIN}"
   VERBATIM)

add_custom_target(supervisor ALL DEPENDS ${SUPERVISOR_BIN})

add_custom_target(supervisor-tests
   COMMENT "Running Go tests for ${SUPERVISOR_RELDIR}"
   WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${GO_PATH}:$ENV{PATH}" CGO_ENABLED=0
      ${GO} test -cover -v ./...)

add_dependencies(go-test supervisor-tests)

install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${SUPERVISOR_BIN}
        DESTINATION ${RSTUDIO_INSTALL_BIN})
