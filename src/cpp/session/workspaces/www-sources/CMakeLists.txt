#
# CMakeLists.txt
#
# Copyright (C) 2021 by RStudio, PBC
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

if(NOT DEFINED RSTUDIO_NODE_VERSION)
   set(RSTUDIO_NODE_VERSION "14.17.5")
endif()
if(DEFINED ENV{RSTUDIO_NODE_VERSION})
   set(RSTUDIO_NODE_VERSION $ENV{RSTUDIO_NODE_VERSION})
endif()

# Detect node.js and yarn; prefer versions supplied by the dependency
# scripts but fall back to whatever is found on path.
find_program(NODEJS
   NAMES node
   PATH_SUFFIXES "bin"
   NO_DEFAULT_PATH
   PATHS "/opt/rstudio-tools/dependencies/common/node/${RSTUDIO_NODE_VERSION}"
         "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../dependencies/common/node/${RSTUDIO_NODE_VERSION}")

if(NOT NODEJS)
   # fall back on any available node.js
   find_program(NODEJS NAMES node)
endif()

if(NODEJS)
   message(STATUS "Using node.js: ${NODEJS}")
else()
   message(FATAL_ERROR "node.js not found (required)")
endif()

find_program(NPM
   NAMES npm
   PATH_SUFFIXES "bin"
   NO_DEFAULT_PATH 
   PATHS "/opt/rstudio-tools/dependencies/node/${RSTUDIO_NODE_VERSION}"
         "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../dependencies/common/node/${RSTUDIO_NODE_VERSION}")

if (NOT NPM)
   find_program(NPM NAMES npm)
endif()

if(NPM)
   message(STATUS "Using npm: ${NPM}")
else()
   message(STATUS "npm not found (required for rsw-homepage)")
   set(NPM npm)
endif()

get_filename_component(NODEJS_PATH ${NODEJS} DIRECTORY CACHE)
get_filename_component(NPM_PATH ${NPM} DIRECTORY CACHE)

# ensure yarn and node are on the path
set(MODIFIED_PATH "${NODEJS_PATH}:${NPM_PATH}:$ENV{PATH}")

add_custom_target(rsw-homepage-npm-install ALL)

# Install node_modules during build phase
add_custom_command(
   TARGET rsw-homepage-npm-install
   PRE_BUILD
   WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${MODIFIED_PATH}"
      ${NPM}
      "install"
   COMMAND ${CMAKE_COMMAND}
      -E env PATH="${MODIFIED_PATH}" NODE_OPTIONS=--openssl-legacy-provider
      ${NPM}
      "run"
      "build")

