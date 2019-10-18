#
# CMakeLists.txt
#
# Copyright (C) 2009-12 by RStudio, Inc.
#

project (PAM_SESSION)

# include files
file(GLOB_RECURSE PAM_SESSION_HEADER_FILES "*.h*")

# find PAM
find_package(PAM REQUIRED)

# source files
set(PAM_SESSION_SOURCE_FILES
   PAMSessionMain.cpp
   PAMSessionOptions.cpp
)

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
   ${SHARED_CORE_SOURCE_DIR}/include
   ${SERVER_CORE_SOURCE_DIR}/include
   ${PAM_INCLUDE_DIR}
)


# define executable
add_stripped_executable(pam-session
               ${PAM_SESSION_SOURCE_FILES} ${PAM_SESSION_HEADER_FILES})

# set link dependencies
target_link_libraries(pam-session
   rstudio-core
   rstudio-server-core
   ${PAM_LIBRARIES}
   ${CRASHPAD_LIBRARIES}
)

# configure test script
configure_file(test.sh test.sh COPYONLY)

# installation rules (only install for SSP/Connect)
if(RSTUDIO_CONFIG_MONITOR_ONLY)
   install(TARGETS pam-session DESTINATION ${RSTUDIO_INSTALL_BIN})
endif()




