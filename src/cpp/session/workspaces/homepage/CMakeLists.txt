#
# CMakeLists.txt
#
# Copyright (C) 2022 by RStudio, PBC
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

cmake_minimum_required(VERSION 3.4.3)
project(RSW_HOMEPAGE)

# defines NODEJS, NODEJS_PATH, NPM, NPM_PATH
include("${CMAKE_CURRENT_LIST_DIR}/../../../../node/CMakeNodeTools.txt")

# ensure yarn and node are on the path
set(MODIFIED_PATH "${NODEJS_PATH}:${NPM_PATH}:$ENV{PATH}")

set(HOMEPAGE_WORKSPACES_API_PATH_PREFIX "./")
set(HOMEPAGE_LAUNCHER_API_PATH_PREFIX "../../../job_launcher_rpc/")
set(HOMEPAGE_SERVER_API_PATH_PREFIX "../../../")

set(WORKBENCH_HOMEPAGE_BUILD_ARGS "")
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
   set(WORKBENCH_HOMEPAGE_BUILD_ARGS "--sourcemap")
endif() 

add_custom_target(rsw-homepage-install ALL)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/.env.production.in ${CMAKE_CURRENT_SOURCE_DIR}/.env.production)

# Install node_modules during build phase
add_custom_command(
   TARGET rsw-homepage-install
   PRE_BUILD
   WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${MODIFIED_PATH}"
      ${NPM}
      "ci"
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${MODIFIED_PATH}"
      ${NPM}
      run
      build
      --
      --base "./" 
      --emptyOutDir
      ${WORKBENCH_HOMEPAGE_BUILD_ARGS}
      VERBATIM
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${MODIFIED_PATH}"
      ${NPX}
      vitest
      run
      VERBATIM
   )


# installation rules
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
   # include all files in debug builds
   install(DIRECTORY dist DESTINATION ${RSTUDIO_INSTALL_SUPPORTING}/homepage)
else()
   # exclude debug files in other builds
   install(DIRECTORY dist DESTINATION ${RSTUDIO_INSTALL_SUPPORTING}/homepage
      PATTERN "debug.*" EXCLUDE
      PATTERN ".gitignore" EXCLUDE)
endif()
