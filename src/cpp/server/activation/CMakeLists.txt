#
# CMakeLists.txt
#
# Copyright (C) 2009-12 by RStudio, Inc.
#

project (RSERVER_ACTIVATION)

# determine target architecture
find_package(TargetArch REQUIRED)
target_architecture(TARGET_ARCHITECTURE)

# determine platform
if(NOT APPLE)
   set(TARGET_PLATFORM "linux/${TARGET_ARCHITECTURE}")
else()
   set(TARGET_PLATFORM "osx")
endif()

# copy library and activation dat file into binary directory
set(TURBO_ACTIVATE_LIB "${CMAKE_CURRENT_BINARY_DIR}/libTurboActivate${CMAKE_SHARED_LIBRARY_SUFFIX}")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/limelm/${TARGET_PLATFORM}/libTurboActivate${CMAKE_SHARED_LIBRARY_SUFFIX}
               ${TURBO_ACTIVATE_LIB}
               COPYONLY)
set(TURBO_ACTIVATE_DAT "${CMAKE_CURRENT_BINARY_DIR}/TurboActivate.dat")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/limelm/TurboActivate.dat
               ${TURBO_ACTIVATE_DAT}
               COPYONLY)

# get md5 sums of turbo activate files
exec_program(cmake ARGS -E md5sum ${TURBO_ACTIVATE_LIB}
             OUTPUT_VARIABLE LIMELM_LIB_MD5)
string(REGEX REPLACE " .*$" "" LIMELM_LIB_MD5 ${LIMELM_LIB_MD5})
exec_program(cmake ARGS -E md5sum ${TURBO_ACTIVATE_DAT}
             OUTPUT_VARIABLE LIMELM_DAT_MD5)
string(REGEX REPLACE " .*$" "" LIMELM_DAT_MD5 ${LIMELM_DAT_MD5})

# configuration
if ("$ENV{LIMELM_VERSION_GUID}" STREQUAL "")
  set(LIMELM_VERSION_GUID "2c36f365521e038cd9e659.78188028")
else()
  set(LIMELM_VERSION_GUID $ENV{LIMELM_VERSION_GUID})
endif()
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/limelm-config.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/limelm-config.h)


# find turbo activate library
find_library(LIB_TURBO_ACTIVATE REQUIRED NAMES TurboActivate
             HINTS ${CMAKE_CURRENT_BINARY_DIR})


# include files
file(GLOB_RECURSE RSERVER_ACTIVATION_HEADER_FILES "*.h*")

# source files
set(RSERVER_ACTIVATION_SOURCE_FILES
   ActivationMain.cpp
   ActivationCommands.cpp
   ActivationOptions.cpp
)

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
   ${CMAKE_CURRENT_SOURCE_DIR}/limelm/include
   ${CMAKE_CURRENT_BINARY_DIR}
)

# define executable
add_executable(license-manager ${RSERVER_ACTIVATION_INCLUDE_FILES}
                               ${RSERVER_ACTIVATION_SOURCE_FILES})

# set run path after install so the library can be located
if(NOT APPLE)
   set_target_properties(license-manager PROPERTIES
                         INSTALL_RPATH \$ORIGIN)
else()
   set(LINK_FLAGS -Wl,-rpath,@executable_path/.)
endif()

# set link dependencies
target_link_libraries(license-manager
   rstudio-core
   ${LIB_TURBO_ACTIVATE}
   ${LINK_FLAGS}
)

# installation rules
install(TARGETS license-manager DESTINATION ${RSTUDIO_INSTALL_BIN})
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/libTurboActivate${CMAKE_SHARED_LIBRARY_SUFFIX}
        DESTINATION ${RSTUDIO_INSTALL_BIN})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/TurboActivate.dat
        DESTINATION ${RSTUDIO_INSTALL_BIN})







