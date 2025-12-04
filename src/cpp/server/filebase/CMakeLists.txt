#
# CMakeLists.txt
#
# Copyright (C) 2022 by RStudio, PBC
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

project(FILEBASE)

# include files
file(GLOB_RECURSE FILEBASE_HEADER_FILES "*.h*")

# set include directories
include_directories(
   ${CORE_SOURCE_DIR}/include
   ${EXT_SOURCE_DIR}
   ${TESTS_INCLUDE_DIR}
   ${FILEBASE_INCLUDE_DIR}
)

set(FILEBASE_SOURCE_FILES
   Filebase.cpp
   FilebaseEventListener.cpp
   FilebaseEvents.cpp
   FilebaseNode.cpp
)

add_stripped_executable(filebase
  ${FILEBASE_SOURCE_FILES}
  FilebaseMain.cpp
)

# set link dependencies
target_link_libraries(filebase
   rstudio-core
   ${Boost_LIBRARIES}
)

# define executable (for running unit tests)
if (RSTUDIO_UNIT_TESTS_ENABLED)
   # Use gtest from vendor directory
   set(GTEST_SOURCE_DIR ${CMAKE_SOURCE_DIR}/src/cpp/tests/cpp/tests/vendor/gtest)
   include_directories(${GTEST_SOURCE_DIR}/include)

   # Add Google Test if not already added
   if(NOT TARGET gtest)
      add_subdirectory(${GTEST_SOURCE_DIR} gtest-build EXCLUDE_FROM_ALL)
   endif()

   file(GLOB_RECURSE FILEBASE_TEST_FILES "*Tests.cpp")

   add_executable(filebase-tests
      TestMain.cpp
      ${FILEBASE_SOURCE_FILES}
      ${FILEBASE_TEST_FILES}
      ${CORE_HEADER_FILES}
   )

   target_link_libraries(filebase-tests
      rstudio-core
      gtest
      pthread
      ${Boost_LIBRARIES}
   )

   enable_testing()
   include(GoogleTest)
   gtest_discover_tests(filebase-tests)
endif()

if(NOT RSTUDIO_SESSION_WIN32)
   install(TARGETS filebase DESTINATION ${RSTUDIO_INSTALL_BIN})
endif()
