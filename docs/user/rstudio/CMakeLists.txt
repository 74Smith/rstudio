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
if ("$ENV{RSTUDIO_BUILD_TYPE}" STREQUAL "")
set(RSTUDIO_BUILD_TYPE "Dev")
else()
set(RSTUDIO_BUILD_TYPE $ENV{RSTUDIO_BUILD_TYPE})
endif()

# set date
string(TIMESTAMP TODAY "%m-%d-%Y")

configure_file(build-site.sh.in ${CMAKE_CURRENT_SOURCE_DIR}/build-site.sh)
configure_file(_variables.yml.in ${CMAKE_CURRENT_SOURCE_DIR}/_variables.yml)

# build site
add_custom_target(build ALL)
add_custom_command(
   TARGET build
   WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
   COMMAND ./build-site.sh ${CPACK_PACKAGE_VERSION})

# Test target to look for broken internal docs links
add_custom_target(check_links
   COMMAND ${CMAKE_COMMAND} -E echo "Checking doc build for broken links..."
   COMMAND ../../test/check-links.sh
   WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
   DEPENDS build
)

# Create a generic test target to run any and all tests
add_custom_target(test ALL
   DEPENDS check_links
)