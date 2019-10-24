#
# CMakeLists.txt
#
# Copyright (C) 2009-12 by RStudio, Inc.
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
   ${SHARED_CORE_SOURCE_DIR}/include
   ${SERVER_CORE_SOURCE_DIR}/include
   ${MONITOR_SOURCE_DIR}/include
)


# define executable
add_stripped_executable(rserver-monitor ${RSERVER_MONITOR_SOURCE_FILES}
                               ${RSERVER_MONITOR_HEADER_FILES})

# set link dependencies
target_link_libraries(rserver-monitor
   rstudio-core
   rstudio-server-core
   rstudio-monitor
   ${CRASHPAD_LIBRARIES}
)

# installation rules
install(TARGETS rserver-monitor DESTINATION ${RSTUDIO_INSTALL_BIN})




