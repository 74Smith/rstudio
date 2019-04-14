#
# CMakeLists.txt
#
# Copyright (C) 2009-19 by RStudio, Inc.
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

project (ADMIN)

# include files
file(GLOB_RECURSE ADMIN_HEADER_FILES "*.h*")

# config file
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/admin-config.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/admin-config.h)

# source files
set(ADMIN_SOURCE_FILES
   AdminMain.cpp
   AdminOptions.cpp
   AdminUtils.cpp
   dashboard/DashboardPage.cpp
   logs/Logs.cpp
   logs/LogsPage.cpp
   sessions/Sessions.cpp
   sessions/SessionsPage.cpp
   stats/StatsPage.cpp
   users/Users.cpp
   users/UserPage.cpp
   users/UsersPage.cpp
)

# set include directories
include_directories(
   include
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
   ${SERVER_CORE_SOURCE_DIR}/include
   ${EXT_SOURCE_DIR}
   ${MONITOR_SOURCE_DIR}/include
   ${SESSION_SOURCE_DIR}/include
   ${CMAKE_CURRENT_BINARY_DIR}
)


# define executable
add_stripped_executable(rserver-admin ${ADMIN_SOURCE_FILES} ${ADMIN_HEADER_FILES})

# add origin rpath for suse/sles
if(RSTUDIO_PACKAGE_VARIANT STREQUAL "SLES")
   set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
   set_target_properties(rserver-admin PROPERTIES
                         INSTALL_RPATH \$ORIGIN)
endif()


# set link dependencies
target_link_libraries(rserver-admin
   rstudio-core
   rstudio-server-core
   rstudio-monitor
   ${CRASHPAD_LIBRARIES}
)

# installation rules
install(TARGETS rserver-admin DESTINATION ${RSTUDIO_INSTALL_BIN})
install(DIRECTORY www-admin DESTINATION ${RSTUDIO_INSTALL_SUPPORTING})

