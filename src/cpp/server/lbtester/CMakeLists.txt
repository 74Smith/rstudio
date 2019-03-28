#
# CMakeLists.txt
#
# Copyright (C) 2009-12 by RStudio, Inc.
#

project (LB_TESTER)

# include files
file(GLOB_RECURSE LB_TESTER_HEADER_FILES "*.h*")

# source files
set(LB_TESTER_SOURCE_FILES
   LbTesterMain.cpp
)

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
)


# define executable
add_stripped_executable(lbtester
               ${LB_TESTER_SOURCE_FILES} ${LB_TESTER_HEADER_FILES})

# set link dependencies
target_link_libraries(lbtester
   rstudio-core
)

# installation rules
# (don't install for now)
# install(TARGETS lbtester DESTINATION ${RSTUDIO_INSTALL_BIN})





