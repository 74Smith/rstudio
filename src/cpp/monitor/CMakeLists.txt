#
# CMakeLists.txt
#
# Copyright (C) 2022 by Posit Software, PBC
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

project (MONITOR)

# include files
file(GLOB_RECURSE MONITOR_HEADER_FILES "*.h*")

# source files
set (MONITOR_SOURCE_FILES
   audit/ConsoleAction.cpp
   events/Event.cpp
   metrics/Metric.cpp
   MonitorClient.cpp
)

if(RSTUDIO_SERVER)
   # pro server-only source files
   set (MONITOR_SOURCE_FILES ${MONITOR_SOURCE_FILES}
      events/EventDatabase.cpp
      events/EventUtils.cpp
      gzlog/gzlog.c
      http/Server.cpp
      metrics/Utilization.cpp
      rrd/RRDTool.cpp
      rrd/RRDGraph.cpp
      rrd/RRDExport.cpp
      graphite/GraphiteService.cpp
      Monitor.cpp
      MonitorClientOverlay.cpp
      metrics/Collector.cpp
      metrics/ProcessInfo.cpp
   )
else()
   # pro desktop-only source files
   set (MONITOR_SOURCE_FILES ${MONITOR_SOURCE_FILES}
      MonitorClientDesktopOverlay.cpp
   ) 
endif()

# create a config file
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/config.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/config.h)

# include directories
include_directories(
   include
   ${CMAKE_CURRENT_BINARY_DIR}
   ${EXT_SOURCE_DIR}
   ${CORE_SOURCE_DIR}/include
   ${SERVER_CORE_SOURCE_DIR}/include
   #
   # session include dir only seems to work properly when used as a relative path
   # ${SESSION_SOURCE_DIR} does not work properly
   ../session/include
   ${SHARED_CORE_SOURCE_DIR}/include
)

# define library
add_library(rstudio-monitor STATIC ${MONITOR_SOURCE_FILES}
                                   ${MONITOR_HEADER_FILES})
define_source_file_names(rstudio-monitor)

# link dependencies
target_link_libraries(rstudio-monitor
   rstudio-core
)

