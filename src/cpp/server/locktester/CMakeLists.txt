#
# CMakeLists.txt
#
# Copyright (C) 2009-12 by RStudio, Inc.
#

project (LOCK_TESTER)

# include files
file(GLOB_RECURSE LOCK_TESTER_HEADER_FILES "*.h*")

# source files
set(LOCK_TESTER_SOURCE_FILES
   LockTesterMain.cpp
)

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
)


# define executable
add_stripped_executable(locktester
               ${LOCK_TESTER_SOURCE_FILES} ${LOCK_TESTER_HEADER_FILES})

# set link dependencies
target_link_libraries(locktester
   rstudio-core
)

# installation rules
install(TARGETS locktester DESTINATION ${RSTUDIO_INSTALL_BIN})





