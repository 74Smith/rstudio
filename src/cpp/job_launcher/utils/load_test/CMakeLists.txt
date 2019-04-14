#
# CMakeLists.txt
#
# Copyright (C) 2018-19 by RStudio, Inc.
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

project (JOB_LAUNCHER_LOAD_TEST)

# include files
file(GLOB_RECURSE JOB_LAUNCHER_LOAD_TEST_HEADER_FILES "include" "*.h*")

# include directories
include_directories(
   ${JOB_LAUNCHER_LOAD_TEST_SOURCE_DIR}/include
   ${JOB_LAUNCHER_IMPLS_SOURCE_DIR}/include
   ${JOB_LAUNCHER_CLIENT_SOURCE_DIR}/include
   ${CMAKE_CURRENT_BINARY_DIR}
   ${CORE_SOURCE_DIR}/include
   ${EXT_SOURCE_DIR}
   ${SERVER_CORE_SOURCE_DIR}/include
)


# define executables
add_executable(launcher-load-test
   GetInfoTestAction.cpp
   GetJobTestAction.cpp
   GetJobsTestAction.cpp
   GetJobOutputStreamTestAction.cpp
   GetJobStatusStreamTestAction.cpp
   LauncherLoadTestMain.cpp
   LauncherLoadTestOptions.cpp
   SubmitJobTestAction.cpp
)

# define link params
target_link_libraries(launcher-load-test
   rstudio-core
   rstudio-server-core
   rstudio-launcher-lib
   rstudio-launcher-impls-lib
   rstudio-launcher-client-lib
)

