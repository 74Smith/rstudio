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

project (MONITOR)

# include files
file(GLOB_RECURSE ADMIN_HEADER_FILES "*.h*")


# source files
set(MONITOR_SOURCE_FILES
   MonitorMain.cpp
   rrd/RRDTool.cpp
)

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
)


# define executable
add_executable(rserver-monitor ${MONITOR_SOURCE_FILES} ${MONITOR_HEADER_FILES})

# set link dependencies
target_link_libraries(rserver-monitor
   rstudio-core
)

# installation rules
install(TARGETS rserver-monitor DESTINATION ${RSTUDIO_INSTALL_BIN})




