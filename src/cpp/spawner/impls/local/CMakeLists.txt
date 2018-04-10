#
# CMakeLists.txt
#
# Copyright (C) 2017 by RStudio, Inc.
#
# Unless you have received this program directly from RStudio pursuant
# to the terms of a commercial license agreement with RStudio, then
# this program is licensed to you under the terms of version 3 of the
# GNU Affero General Public License. This program is distributed WITHOUT
# ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
# MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
# AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
#
#

project (LOCAL_SPAWNER)

# include files
file(GLOB_RECURSE LOCAL_SPAWNER_HEADER_FILES "*.h*")

# source files
set (LOCAL_SPAWNER_SOURCE_FILES
   Api.cpp
   FileUtils.cpp
   LocalOutputStream.cpp
   LocalResourceUtilizationStream.cpp
   Options.cpp
   ProcessSpawning.cpp
   ResourceUtilization.cpp
)

# include directories
include_directories(
   include
   ${TESTS_INCLUDE_DIR}
   ${CMAKE_CURRENT_BINARY_DIR}
   ${CORE_SOURCE_DIR}/include
   ${SPAWNER_SOURCE_DIR}/include
)

# define executable
add_executable(rstudio-local-spawner LocalSpawnerMain.cpp
   ${LOCAL_SPAWNER_SOURCE_FILES}
   ${LOCAL_SPAWNER_HEADER_FILES}
)

# add origin rpath for suse/sles
if(RSTUDIO_PACKAGE_VARIANT STREQUAL "SLES")
   set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
   set_target_properties(rstudio-local-spawner PROPERTIES
                         INSTALL_RPATH \$ORIGIN)
endif()

# link dependencies
target_link_libraries(rstudio-local-spawner
   rstudio-core
   rstudio-spawner-lib
   rstudio-spawner-impls-lib
)

# install binary
install(TARGETS rstudio-local-spawner DESTINATION ${RSTUDIO_INSTALL_BIN})

# define executable (for running unit tests)
if (RSTUDIO_UNIT_TESTS_ENABLED)

   file(GLOB_RECURSE LOCAL_SPAWNER_TEST_FILES "tests/*Tests.cpp")

   add_executable(local-spawner-tests
      tests/TestMain.cpp
      ${LOCAL_SPAWNER_SOURCE_FILES}
      ${LOCAL_SPAWNER_TEST_FILES}
      ${CORE_HEADER_FILES}
   )

   target_link_libraries(local-spawner-tests
      rstudio-core
      rstudio-spawner-lib
      rstudio-spawner-impls-lib
   )
endif()
