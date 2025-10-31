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
project(INSPECTOR)

set(INSPECTOR_BIN "pwb-inspector")
set(INSPECTOR_SOURCES
    main.go
    go.mod
    go.sum
    cmd/root.go
    pkg/config/config.go
    pkg/discovery/inspection.go
    pkg/discovery/python_inspection.go
    pkg/models/environment.go
    pkg/pet/client.go
    pkg/utils/command_runner.go
    pkg/utils/symlink.go)

# Display-friendly directory.
file(RELATIVE_PATH INSPECTOR_RELDIR ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})

add_custom_command(
   COMMENT "Building Go executable ${INSPECTOR_RELDIR}/${INSPECTOR_BIN}"
   OUTPUT ${INSPECTOR_BIN}
   DEPENDS ${INSPECTOR_SOURCES}
   WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${GO_PATH}:$ENV{PATH}" CGO_ENABLED=0
      ${GO} build
      -ldflags "-s -w"
      -trimpath -buildmode=pie
      -o "${CMAKE_CURRENT_BINARY_DIR}/${INSPECTOR_BIN}"
   VERBATIM)

add_custom_target(inspector ALL DEPENDS ${INSPECTOR_BIN})

add_custom_target(inspector-tests
   COMMENT "Running Go tests for ${INSPECTOR_RELDIR}"
   WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${GO_PATH}:$ENV{PATH}" CGO_ENABLED=0
      ${GO} test -cover -v ./...)

add_dependencies(go-test inspector-tests)

install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${INSPECTOR_BIN}
        DESTINATION ${RSTUDIO_INSTALL_BIN})