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
if(NOT COMPILER_SUPPORTS_CXX11)
   message(FATAL_ERROR "The compiler ${CMAKE_CXX_COMPILER} has no C++11 support. Please use a different C++ compiler.")
endif()

# include files
file(GLOB_RECURSE SPAWNER_HEADER_FILES "include" "*.h*")

# lib source files
set (SPAWNER_LIB_SOURCE_FILES
   ConfigParams.cpp
   Util.cpp
   plugins/Plugin.cpp
   plugins/PluginMessage.cpp
   plugins/PluginMessageHandler.cpp
   plugins/PluginRequest.cpp
   plugins/PluginResponse.cpp
)

# exe source files
set (SPAWNER_EXE_SOURCE_FILES
   Routing.cpp
   SpawnerApi.cpp
   SpawnerConfig.cpp
   SpawnerServer.cpp
   plugins/PluginHeartbeatTimer.cpp
   plugins/PluginManager.cpp
)

# include directories
include_directories(
   ${SPAWNER_SOURCE_DIR}/include
   ${TESTS_INCLUDE_DIR}
   ${CMAKE_CURRENT_BINARY_DIR}
   ${CORE_SOURCE_DIR}/include
)

# define static library
add_library(rstudio-spawner-lib STATIC ${SPAWNER_LIB_SOURCE_FILES} ${SPAWNER_HEADER_FILES})
set_target_properties(rstudio-spawner-lib PROPERTIES COMPILE_FLAGS "-std=c++11")
target_link_libraries(rstudio-spawner-lib
   rstudio-core
)

# define executable
add_executable(rstudio-spawner SpawnerMain.cpp
                               ${SPAWNER_EXE_SOURCE_FILES}
                               ${SPAWNER_HEADER_FILES}
)
set_target_properties(rstudio-spawner PROPERTIES COMPILE_FLAGS "-std=c++11")

# link dependencies
target_link_libraries(rstudio-spawner
   rstudio-core
   rstudio-spawner-lib
)

# install binary
install(TARGETS rstudio-spawner DESTINATION ${RSTUDIO_INSTALL_BIN})

# define executable (for running unit tests)
if (RSTUDIO_UNIT_TESTS_ENABLED)

   file(GLOB_RECURSE SPAWNER_TEST_FILES "tests/*Tests.cpp")

   add_executable(spawner-tests
      tests/TestMain.cpp
      tests/PluginManagerSingleton.cpp
      ${SPAWNER_EXE_SOURCE_FILES}
      ${SPAWNER_TEST_FILES}
      ${CORE_HEADER_FILES}
   )
   set_target_properties(spawner-tests PROPERTIES COMPILE_FLAGS "-std=c++11")

   target_link_libraries(spawner-tests
      rstudio-core
      rstudio-spawner-lib
   )
endif()

# impls project
add_subdirectory(impls)
