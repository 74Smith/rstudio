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

project (SPAWNER)

# enable c++11
include(CheckCXXCompilerFlag)
CHECK_CXX_COMPILER_FLAG("-std=c++11" COMPILER_SUPPORTS_CXX11)
if(COMPILER_SUPPORTS_CXX11)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++11")
else()
        message(FATAL_ERROR "The compiler ${CMAKE_CXX_COMPILER} has no C++11 support. Please use a different C++ compiler.")
endif()

# include files
file(GLOB_RECURSE SPAWNER_HEADER_FILES "*.h*")

# source files
set (SPAWNER_SOURCE_FILES
   ConfigParams.cpp
   Routing.cpp
   SpawnerApi.cpp
   SpawnerConfig.cpp
   SpawnerServer.cpp
   Util.cpp
   plugins/Plugin.cpp
   plugins/PluginManager.cpp
   plugins/PluginMessageHandler.cpp
   plugins/PluginRequest.cpp
   plugins/PluginResponse.cpp
)

# include directories
include_directories(
   include
   ${TESTS_INCLUDE_DIR}
   ${CMAKE_CURRENT_BINARY_DIR}
   ${CORE_SOURCE_DIR}/include
)

# define executable
add_executable(rstudio-spawner SpawnerMain.cpp
                               ${SPAWNER_SOURCE_FILES}
                               ${SPAWNER_HEADER_FILES})

# link dependencies
target_link_libraries(rstudio-spawner
   rstudio-core
)

# install binary
install(TARGETS rstudio-spawner DESTINATION ${RSTUDIO_INSTALL_BIN})

# define executable (for running unit tests)
if (RSTUDIO_UNIT_TESTS_ENABLED)

   file(GLOB_RECURSE SPAWNER_TEST_FILES "tests/*Tests.cpp")

   add_executable(spawner-tests
      tests/TestMain.cpp
      tests/PluginManagerSingleton.cpp
      ${SPAWNER_SOURCE_FILES}
      ${SPAWNER_TEST_FILES}
      ${CORE_HEADER_FILES}
   )

   target_link_libraries(spawner-tests
      rstudio-core
   )
endif()
