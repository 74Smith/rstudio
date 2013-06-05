#
# CMakeLists.txt
#
# Copyright (C) 2009-12 by RStudio, Inc.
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

project (RSERVER_MONITOR)

# include files
file(GLOB_RECURSE RSERVER_MONITOR_HEADER_FILES "*.h*")


# source files
set(RSERVER_MONITOR_SOURCE_FILES
   MonitorMain.cpp
   MonitorOptions.cpp
)

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
   ${SERVER_SOURCE_DIR}/include
   ${MONITOR_SOURCE_DIR}/include
)


# define executable
add_executable(rserver-monitor ${RSERVER_MONITOR_SOURCE_FILES}
                               ${RSERVER_MONITOR_HEADER_FILES})

# set link dependencies
target_link_libraries(rserver-monitor
   rstudio-core
   rstudio-monitor
)

# installation rules
install(TARGETS rserver-monitor DESTINATION ${RSTUDIO_INSTALL_BIN})




