#
# CMakeLists.txt
#
# Copyright (C) 2023 by Posit Software, PBC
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

project (UserServiceCommands)

file(GLOB_RECURSE USER_SERVICE_HEADER_FILES "*.h*")

# source files
set(USER_SERVICE_SOURCE_FILES
   UserServiceHelperMain.cpp
)

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
   ${SERVER_CORE_SOURCE_DIR}/include
   ${SHARED_CORE_SOURCE_DIR}/include
   ${CMAKE_CURRENT_BINARY_DIR}
)


# define executable
add_stripped_executable(workbench-user-service-helper
               ${USER_SERVICE_SOURCE_FILES} ${USER_SERVICE_HEADER_FILES})

# set link dependencies
target_link_libraries(workbench-user-service-helper
   rstudio-core
   rstudio-server-core
   ${CRASHPAD_LIBRARIES}
)

# installation rules
install(TARGETS workbench-user-service-helper DESTINATION ${RSTUDIO_INSTALL_BIN})
