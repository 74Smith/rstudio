#
# CMakeLists.txt
#
# Copyright (C) 2017 by RStudio, Inc.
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

project (SPAWNER_UTILS)

# include files
file(GLOB_RECURSE SPAWNER_UTILS_HEADER_FILES "include" "*.h*")

# include directories
include_directories(
   ${SPAWNER_UTILS_SOURCE_DIR}/include
   ${CMAKE_CURRENT_BINARY_DIR}
   ${CORE_SOURCE_DIR}/include
   ${SERVER_CORE_SOURCE_DIR}/include
)


# define executable
add_executable(mkcookie MkCookieMain.cpp)

# define link params
target_link_libraries(mkcookie
   rstudio-core
   rstudio-server-core
)

