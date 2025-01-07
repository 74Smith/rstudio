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
project(GIT_CREDENTIAL)

# Git convention dictates that the binary be called "git-credential-X".
set(GIT_CREDENTIAL_BIN "git-credential-pwb")
set(GIT_CREDENTIAL_SOURCES go.mod go.sum main.go)

# Display-friendly directory.
file(RELATIVE_PATH GIT_CREDENTIAL_RELDIR ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})

add_custom_command(
   COMMENT "Building Go executable ${GIT_CREDENTIAL_RELDIR}/${GIT_CREDENTIAL_BIN}"
   OUTPUT ${GIT_CREDENTIAL_BIN}
   DEPENDS ${GIT_CREDENTIAL_SOURCES}
   WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${GO_PATH}:$ENV{PATH}" CGO_ENABLED=0
      ${GO} build
      -ldflags "-s -w"
      -trimpath -buildmode=pie
      -o "${CMAKE_CURRENT_BINARY_DIR}/${GIT_CREDENTIAL_BIN}"
   VERBATIM)

add_custom_target(git-credential ALL DEPENDS ${GIT_CREDENTIAL_BIN})

add_custom_target(git-credential-tests
   COMMENT "Running Go tests for ${GIT_CREDENTIAL_RELDIR}"
   WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${GO_PATH}:$ENV{PATH}" CGO_ENABLED=0
      ${GO} test -cover -v ./...)

add_dependencies(go-test git-credential-tests)

install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${GIT_CREDENTIAL_BIN}
        DESTINATION ${RSTUDIO_INSTALL_BIN})
