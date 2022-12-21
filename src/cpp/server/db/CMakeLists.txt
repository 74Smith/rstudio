#
# CMakeLists.txt
#
# Copyright (C) 2022 by RStudio, PBC
#

project (DB)

# include files
file(GLOB_RECURSE DB_HEADER_FILES "*.h*")

# source files
set(DB_SOURCE_FILES
   DbMain.cpp
   DbOptions.cpp
)

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
   ${SERVER_CORE_SOURCE_DIR}/include
   ${SHARED_CORE_SOURCE_DIR}/include
   ${CMAKE_CURRENT_BINARY_DIR}
)


# define executable
add_stripped_executable(rserver-db
               ${DB_SOURCE_FILES} ${DB_HEADER_FILES})

# set link dependencies
target_link_libraries(rserver-db
   rstudio-core
   rstudio-core-db
   rstudio-server-core
   rstudio-server-core-db
   ${CRASHPAD_LIBRARIES}
)

# installation rules
install(TARGETS rserver-db DESTINATION ${RSTUDIO_INSTALL_BIN})
