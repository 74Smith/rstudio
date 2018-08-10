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

project (SPAWNER_IMPLS)

# include files
file(GLOB_RECURSE SPAWNER_IMPLS_HEADER_FILES "include" "*.h*")

# source files
set (SPAWNER_IMPLS_SOURCE_FILES
   ApiBase.cpp
   FrameworkCommunicator.cpp
   Job.cpp
   JobRepository.cpp
   JobStatusNotifier.cpp
   JobStatusStream.cpp
   OutputStream.cpp
   ResourceUtilizationStream.cpp
   Util.cpp
)

# include directories
include_directories(
   include
   ${CMAKE_CURRENT_BINARY_DIR}
   ${CORE_SOURCE_DIR}/include
   ${SPAWNER_SOURCE_DIR}/include
)

# define static library
add_library(rstudio-spawner-impls-lib STATIC ${SPAWNER_IMPLS_SOURCE_FILES} ${SPAWNER_IMPLS_HEADER_FILES})
target_link_libraries(rstudio-spawner-impls-lib
   rstudio-core
   rstudio-spawner-lib
)

# define executable (for running unit tests)
#
#if (RSTUDIO_UNIT_TESTS_ENABLED)
#
#   file(GLOB_RECURSE SPAWNER_IMPLS_TEST_FILES "tests/*Tests.cpp")
#
#   add_executable(spawner-impls-tests
#      tests/TestMain.cpp
#      ${SPAWNER_IMPLS_SOURCE_FILES}
#      ${SPAWNER_IMPLS_TEST_FILES}
#      ${CORE_HEADER_FILES}
#      ${SPAWNER_HEADER_FILES}
#   )

#   target_link_libraries(spawner-impls-tests
#      rstudio-core
#      rstudio-spawner-impls-lib
#   )
#endif()

# cluster impl directories
add_subdirectory(local)
add_subdirectory(kubernetes)
