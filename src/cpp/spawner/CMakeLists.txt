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

project (SPAWNER)

# include files
file(GLOB_RECURSE SPAWNER_HEADER_FILES "*.h*")

# source files
set (SPAWNER_SOURCE_FILES
   Cluster.cpp
   SpawnerConfig.cpp
   SpawnerMain.cpp
)

# create a config file
#configure_file(${CMAKE_CURRENT_SOURCE_DIR}/config.h.in
#               ${CMAKE_CURRENT_BINARY_DIR}/config.h)

# include directories
include_directories(
   include
   ${CMAKE_CURRENT_BINARY_DIR}
   ${CORE_SOURCE_DIR}/include
)

# define executable
add_executable(rstudio-spawner ${SPAWNER_SOURCE_FILES}
                               ${SPAWNER_HEADER_FILES})

# link dependencies
target_link_libraries(rstudio-spawner
   rstudio-core
)

# install binary
install(TARGETS rstudio-spawner DESTINATION ${RSTUDIO_INSTALL_BIN})
