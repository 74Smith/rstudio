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

project (WORKSPACES)

# config file
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/workspaces-config.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/workspaces-config.h)


# include files
file(GLOB_RECURSE WORKSPACES_HEADER_FILES "*.h*")

# source files
set(WORKSPACES_SOURCE_FILES
   WorkspacesApi.cpp
   WorkspacesHome.cpp
   WorkspacesMain.cpp
   WorkspacesOptions.cpp
   WorkspacesServer.cpp
)

# set include directories
include_directories(
   ${CORE_SOURCE_DIR}/include
   ${SERVER_CORE_SOURCE_DIR}/include
   ${SESSION_SOURCE_DIR}/include
   ${MONITOR_SOURCE_DIR}/include
   ${CMAKE_CURRENT_BINARY_DIR}
)

# define executable
add_stripped_executable(rworkspaces ${WORKSPACES_SOURCE_FILES} ${WORKSPACES_HEADER_FILES})

# include the www-sources lists file to install and build webapp to www-workspaces
add_subdirectory(www-sources)
add_dependencies(rworkspaces rsw-homepage-legacy-install)

add_subdirectory(homepage)
add_dependencies(rworkspaces rsw-homepage-install)

# set link dependencies
target_link_libraries(rworkspaces
   rstudio-core
   rstudio-server-core
   ${RSTUDIO_CORE_ZLIB}
   rstudio-monitor
   ${CRASHPAD_LIBRARIES}
)

# installation rules
install(TARGETS rworkspaces DESTINATION ${RSTUDIO_INSTALL_BIN})
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
   # include all files in debug builds
   install(DIRECTORY www-workspaces DESTINATION ${RSTUDIO_INSTALL_SUPPORTING})
else()
   # exclude debug files in other builds
   install(DIRECTORY www-workspaces DESTINATION ${RSTUDIO_INSTALL_SUPPORTING}
      PATTERN "debug.*" EXCLUDE
      PATTERN ".gitignore" EXCLUDE)
endif()


