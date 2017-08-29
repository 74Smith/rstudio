#
# CMakeLists.txt
#
# Copyright (C) 2009-17 by RStudio, Inc.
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
file(GLOB_RECURSE MONITOR_HEADER_FILES "*.h*")

# source files
set (MONITOR_SOURCE_FILES
   audit/ConsoleAction.cpp
   events/Event.cpp
   metrics/Metric.cpp
   MonitorClient.cpp
   MonitorClientOverlay.cpp
)

# pro source files (desktop and server) 
set (MONITOR_SOURCE_FILES ${MONITOR_SOURCE_FILES}
   # none 
)
if(RSTUDIO_DESKTOP)
   # pro desktop-only source files
   set (MONITOR_SOURCE_FILES ${MONITOR_SOURCE_FILES}
      # none
   )
elseif(RSTUDIO_SERVER)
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
   )
   if(NOT APPLE)
      set (MONITOR_SOURCE_FILES ${MONITOR_SOURCE_FILES}
         metrics/Collector.cpp
         metrics/ProcessInfo.cpp
      )
   endif()
endif()

# create a config file
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/config.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/config.h)

# include directories
include_directories(
   include
   ${CMAKE_CURRENT_BINARY_DIR}
   ${CORE_SOURCE_DIR}/include
)

# define library
add_library(rstudio-monitor STATIC ${MONITOR_SOURCE_FILES}
                                   ${MONITOR_HEADER_FILES})

# link dependencies
target_link_libraries(rstudio-monitor
   rstudio-core
)

