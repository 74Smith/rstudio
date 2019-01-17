#
# CMakeLists.txt
#
# Copyright (C) 2017-18 by RStudio, Inc.
#

project (SESSION-REAPER)

# include files
file(GLOB_RECURSE SESSION_REAPER_HEADER_FILES "*.h*")

# source files
set(SESSION_REAPER_SOURCE_FILES
   SessionReaperMain.cpp
   SessionReaperOptions.cpp
)

# generate config file
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/session-reaper-config.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/session-reaper-config.h)

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
   ${SERVER_CORE_SOURCE_DIR}/include
   ${SESSION_SOURCE_DIR}/include
   ${CMAKE_CURRENT_BINARY_DIR}
)

# define executable
add_stripped_executable(rserver-session-reaper
               ${SESSION_REAPER_SOURCE_FILES} ${SESSION_REAPER_HEADER_FILES})

# add origin rpath for suse/sles
if(RSTUDIO_PACKAGE_VARIANT STREQUAL "SLES")
   set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
   set_target_properties(rserver-session-reaper PROPERTIES
                         INSTALL_RPATH \$ORIGIN)
endif()


# set link dependencies
target_link_libraries(rserver-session-reaper
   rstudio-core
   rstudio-server-core
   cap
   ${CRASHPAD_LIBRARIES}
)

# installation rules
install(TARGETS rserver-session-reaper DESTINATION ${RSTUDIO_INSTALL_BIN})
