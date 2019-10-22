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

# add origin rpath for suse/sles
if(RSTUDIO_PACKAGE_VARIANT STREQUAL "SLES")
   set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
   set_target_properties(rserver-monitor PROPERTIES
                         INSTALL_RPATH \$ORIGIN)
endif()


# set link dependencies
target_link_libraries(rserver-monitor
   rstudio-core
   rstudio-server-core
   rstudio-monitor
   ${CRASHPAD_LIBRARIES}
)

# installation rules
install(TARGETS rserver-monitor DESTINATION ${RSTUDIO_INSTALL_BIN})




