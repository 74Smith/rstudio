#
# CMakeLists.txt
#
# Copyright (C) 2018 by RStudio, Inc.
#

project (RPC_SEND)

# include files
file(GLOB_RECURSE RPC_SEND_HEADER_FILES "*.h*")

# source files
set(RPC_SEND_SOURCE_FILES
   RpcSendMain.cpp
)

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
)


# define executable
add_stripped_executable(rpcsend
               ${RPC_SEND_SOURCE_FILES} ${RPC_SEND_HEADER_FILES})

# set link dependencies
target_link_libraries(rpcsend
   rstudio-core
   rstudio-server-core
)

# installation rules
install(TARGETS rpcsend DESTINATION ${RSTUDIO_INSTALL_BIN})

