#
# CMakeLists.txt
#
# Copyright (C) 2022 by RStudio, PBC
#

cmake_minimum_required(VERSION 2.6)
project (Doc)

# version info; copied from CMakeGlobals so this directory can be built
# independently (without reading the entire rstudio-pro repo)
if ("$ENV{RSTUDIO_BUILD_TYPE}" STREQUAL "")
set(RSTUDIO_BUILD_TYPE "Dev")
else()
set(RSTUDIO_BUILD_TYPE $ENV{RSTUDIO_BUILD_TYPE})
endif()

if ("$ENV{RSTUDIO_VERSION}" STREQUAL "")
string(TIMESTAMP CPACK_PACKAGE_VERSION_MAJOR "%Y.%m.999")
set(RSTUDIO_UNVERSIONED_BUILD TRUE)
else()
set(CPACK_PACKAGE_VERSION_MAJOR $ENV{RSTUDIO_VERSION})
endif()
set(CPACK_PACKAGE_VERSION "${CPACK_PACKAGE_VERSION_MAJOR}")

if ("$ENV{DOCS_REVISION}" STREQUAL "")
set(CPACK_DOCS_REVISION "999999")
else ()
set(CPACK_DOCS_REVISION "$ENV{DOCS_REVISION}")
endif()

# set date
string(TIMESTAMP TODAY "%m-%d-%Y")

configure_file(build-book.sh.in ${CMAKE_CURRENT_SOURCE_DIR}/build-book.sh)
configure_file(_variables.yml.in ${CMAKE_CURRENT_SOURCE_DIR}/_variables.yml)

# build book
add_custom_target(build_book ALL)
add_custom_command(
   TARGET build_book
   WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
   COMMAND ./build-book.sh ${CPACK_PACKAGE_VERSION})

