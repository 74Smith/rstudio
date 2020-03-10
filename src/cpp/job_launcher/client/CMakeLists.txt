#
# CMakeLists.txt
#
# Copyright (C) 2018-19 by RStudio, PBC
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

project (JOB_LAUNCHER_CLIENT)

# include files
file(GLOB_RECURSE JOB_LAUNCHER_CLIENT_HEADER_FILES "include" "*.h*")

# source files
set (JOB_LAUNCHER_CLIENT_SOURCE_FILES
   LauncherClient.cpp
)

# include directories
include_directories(
   include
   ${CMAKE_CURRENT_BINARY_DIR}
   ${CORE_SOURCE_DIR}/include
   ${EXT_SOURCE_DIR}
   ${JOB_LAUNCHER_SOURCE_DIR}/include
   ${JOB_LAUNCHER_IMPLS_SOURCE_DIR}/include
)

# define static library
add_library(rstudio-launcher-client-lib STATIC ${JOB_LAUNCHER_CLIENT_SOURCE_FILES} ${JOB_LAUNCHER_CLIENT_HEADER_FILES})
define_source_file_names(rstudio-launcher-client-lib)
target_link_libraries(rstudio-launcher-client-lib
   rstudio-core
   rstudio-launcher-lib
   rstudio-launcher-impls-lib
)

# define executable (for running unit tests)
if (RSTUDIO_UNIT_TESTS_ENABLED)

   file(GLOB_RECURSE JOB_LAUNCHER_CLIENT_TEST_FILES "tests/*Tests.cpp")

   add_stripped_executable(launcher-client-tests
      tests/TestMain.cpp
      ${JOB_LAUNCHER_CLIENT_SOURCE_FILES}
      ${JOB_LAUNCHER_CLIENT_TEST_FILES}
      ${CORE_HEADER_FILES}
      ${JOB_LAUNCHER_HEADER_FILES}
      ${JOB_LAUNCHER_IMPLS_HEADER_FILES}
   )

   target_link_libraries(launcher-client-tests
      rstudio-core
      rstudio-launcher-lib
      rstudio-launcher-impls-lib
   )
endif()

