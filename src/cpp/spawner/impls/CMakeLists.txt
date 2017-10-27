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

project (SPAWNER_IMPL)

# enable c++11
include(CheckCXXCompilerFlag)
CHECK_CXX_COMPILER_FLAG("-std=c++11" COMPILER_SUPPORTS_CXX11)
if(NOT COMPILER_SUPPORTS_CXX11)
    message(FATAL_ERROR "The compiler ${CMAKE_CXX_COMPILER} has no C++11 support. Please use a different C++ compiler.")
endif()

# include files
file(GLOB_RECURSE SPAWNER_IMPL_HEADER_FILES "include" "*.h*")

# source files
set (SPAWNER_IMPL_SOURCE_FILES
   FrameworkCommunicator.cpp
)

# include directories
include_directories(
   include
   ${CMAKE_CURRENT_BINARY_DIR}
   ${CORE_SOURCE_DIR}/include
   ${SPAWNER_SOURCE_DIR}/include
)

# define static library
add_library(rstudio-spawner-impl-lib STATIC ${SPAWNER_IMPL_SOURCE_FILES} ${SPAWNER_IMPL_HEADER_FILES})
set_target_properties(rstudio-spawner-impl-lib PROPERTIES COMPILE_FLAGS "-std=c++11")
target_link_libraries(rstudio-spawner-impl-lib
   rstudio-core
   rstudio-spawner-lib
)

# define executable (for running unit tests)
if (RSTUDIO_UNIT_TESTS_ENABLED)

   file(GLOB_RECURSE SPAWNER_IMPL_TEST_FILES "tests/*Tests.cpp")

   #add_executable(local-spawner-tests
   #   ${SPAWNER_SOURCE_FILES}
   #   ${SPAWNER_TEST_FILES}
   #   ${CORE_HEADER_FILES}
   #)

   #target_link_libraries(local-spawner-tests
   #   rstudio-core
   #)
endif()

# cluster impl directories
add_subdirectory(local)
