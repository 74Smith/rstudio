#
# CMakeLists.txt
#
# Copyright (C) 2018 by RStudio, Inc.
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

project (KUBERNETES_LAUNCHER_UTILS)

# include files
file(GLOB_RECURSE KUBERNETES_LAUNCHER_UTILS_HEADER_FILES "*.h*")

# include directories
include_directories(
   ${CMAKE_CURRENT_BINARY_DIR}
   ${CORE_SOURCE_DIR}/include
   ${JOB_LAUNCHER_SOURCE_DIR}/include
   ${KUBERNETES_LAUNCHER_UTILS_SOURCE_DIR}/include
   ${EXT_SOURCE_DIR}
)

# define executables
add_executable(sendstdin SendStdin.cpp)
add_executable(readlogs ReadLogs.cpp)
add_executable(podwatch PodWatch.cpp)

# link dependencies
target_link_libraries(sendstdin
   rstudio-core
)

target_link_libraries(readlogs
   rstudio-core
)

target_link_libraries(podwatch
   rstudio-core
)
