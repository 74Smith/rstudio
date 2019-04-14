#
# CMakeLists.txt
#
# Copyright (C) 2009-19 by RStudio, Inc.
#

project (LAUNCHER)

# include files
file(GLOB_RECURSE LAUNCHER_HEADER_FILES "*.h*")

# find PAM
find_package(PAM REQUIRED)

# source files
set(LAUNCHER_SOURCE_FILES
   LauncherMain.cpp
   LauncherOptions.cpp
   LauncherServer.cpp
)

# generate config file
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/launcher-config.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/launcher-config.h)

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
   ${SERVER_CORE_SOURCE_DIR}/include
   ${MONITOR_SOURCE_DIR}/include
   ${PAM_INCLUDE_DIR}
   ${EXT_SOURCE_DIR}
   ${CMAKE_CURRENT_BINARY_DIR}
)


# define executable
add_stripped_executable(rserver-launcher
               ${LAUNCHER_SOURCE_FILES} ${LAUNCHER_HEADER_FILES})

# add origin rpath for suse/sles
if(RSTUDIO_PACKAGE_VARIANT STREQUAL "SLES")
   set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
   set_target_properties(rserver-launcher PROPERTIES
                         INSTALL_RPATH \$ORIGIN)
endif()


# set link dependencies
target_link_libraries(rserver-launcher
   rstudio-core
   rstudio-server-core
   rstudio-monitor
   ${PAM_LIBRARIES}
   ${CRASHPAD_LIBRARIES}
)

# installation rules
install(TARGETS rserver-launcher DESTINATION ${RSTUDIO_INSTALL_BIN})
install(DIRECTORY www-launcher DESTINATION ${RSTUDIO_INSTALL_SUPPORTING})



