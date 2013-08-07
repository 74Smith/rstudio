#
# CMakeLists.txt
#
# Copyright (C) 2009-11 by RStudio, Inc.
#
#

project(PAMTESTER)

# external project module
include(ExternalProject)

set(PAMTESTER_RELEASE pamtester-0.1.2)
ExternalProject_Add(
   pamtester
   SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/${PAMTESTER_RELEASE}
   BINARY_DIR ${CMAKE_CURRENT_BINARY_DIR}/pamtester
   CONFIGURE_COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/${PAMTESTER_RELEASE}/configure
   BUILD_COMMAND make
   INSTALL_COMMAND ""
)

install(PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/pamtester/src/pamtester"
                  DESTINATION ${RSTUDIO_INSTALL_BIN})


