#
# CMakeLists.txt
#
# Copyright (C) 2009-12 by RStudio, Inc.
#

project (SANDBOX)

# include files
file(GLOB_RECURSE SANDBOX_HEADER_FILES "*.h*")

# source files
set(SANDBOX_SOURCE_FILES
   SandboxMain.cpp
   SandboxOptions.cpp
)

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
   ${SHARED_CORE_SOURCE_DIR}/include
   ${SERVER_CORE_SOURCE_DIR}/include
)

# define executable
add_stripped_executable(rsandbox
               ${SANDBOX_SOURCE_FILES} ${SANDBOX_HEADER_FILES})

# set link dependencies
target_link_libraries(rsandbox
   rstudio-core
   rstudio-server-core
)

# configure test script
configure_file(test.sh test.sh COPYONLY)

# installation rules (only install for SSP/Connect)
install(TARGETS rsandbox DESTINATION ${RSTUDIO_INSTALL_BIN})
