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

project (ADMIN)

# include files
file(GLOB_RECURSE ADMIN_HEADER_FILES "*.h*")

# config file
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/admin-config.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/admin-config.h)

# source files
set(ADMIN_SOURCE_FILES
   AdminOptions.cpp
   AdminUtils.cpp
   Format.cpp
   dashboard/DashboardPage.cpp
   logs/Logs.cpp
   logs/LogsPage.cpp
   sessions/Sessions.cpp
   sessions/SessionsPage.cpp
   stats/StatsPage.cpp
   users/Users.cpp
   users/UserPage.cpp
   users/UsersPage.cpp
)

# set include directories
include_directories(
   include
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
   ${SERVER_CORE_SOURCE_DIR}/include
   ${EXT_SOURCE_DIR}
   ${MONITOR_SOURCE_DIR}/include
   ${SESSION_SOURCE_DIR}/include
   ${CMAKE_CURRENT_BINARY_DIR}
)


# define executable
add_stripped_executable(rserver-admin
   AdminMain.cpp
   ${ADMIN_SOURCE_FILES}
   ${ADMIN_HEADER_FILES}
)

# set link dependencies
target_link_libraries(rserver-admin
   rstudio-core
   rstudio-server-core
   rstudio-monitor
)

# installation rules
install(TARGETS rserver-admin DESTINATION ${RSTUDIO_INSTALL_BIN})
install(DIRECTORY www-admin DESTINATION ${RSTUDIO_INSTALL_SUPPORTING})

# test files
if (RSTUDIO_UNIT_TESTS_ENABLED)
   # Use gtest from vendor directory
   set(GTEST_SOURCE_DIR ${CMAKE_SOURCE_DIR}/src/cpp/tests/cpp/tests/vendor/gtest)
   include_directories(${GTEST_SOURCE_DIR}/include)

   # Add Google Test if not already added
   if(NOT TARGET gtest)
      add_subdirectory(${GTEST_SOURCE_DIR} gtest-build EXCLUDE_FROM_ALL)
   endif()

   set(ADMIN_TEST_FILES
      FormatTests.cpp
   )

   set(ADMIN_TEST_SOURCE_FILES
      Format.cpp
   )

   list(APPEND ADMIN_SOURCE_FILES ${ADMIN_TEST_FILES})

   add_executable(rserver-admin-tests
      ../TestMain.cpp
      ${ADMIN_TEST_FILES}
      ${ADMIN_TEST_SOURCE_FILES}
      ${CORE_HEADER_FILES}
      ${SERVER_HEADER_FILES}
      ${ADMIN_HEADER_FILES}
   )

   target_link_libraries(rserver-admin-tests
      rstudio-core
      rstudio-server-core
      rstudio-monitor
      prometheus-cpp::core
      gtest
      pthread
      ${SOCI_LIBRARIES}
      ${SERVER_SYSTEM_LIBRARIES}
   )

   enable_testing()
   include(GoogleTest)
   gtest_discover_tests(rserver-admin-tests)

endif()
