#
# CMakeLists.txt
#
# Copyright (C) 2021 by RStudio, PBC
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

project (KUBERNETES_LAUNCHER)

# include files
file(GLOB_RECURSE KUBERNETES_LAUNCHER_HEADER_FILES "*.h*")

# source files
set (KUBERNETES_LAUNCHER_SOURCE_FILES
   Api.cpp
   KubernetesApi.cpp
   KubernetesObjectHelpers.cpp
   KubernetesJobRepository.cpp
   KubernetesJobStatusWatcher.cpp
   KubernetesOutputStream.cpp
   KubernetesResourceUtilizationStream.cpp
   Options.cpp
   UserProfiles.cpp
   WebsocketClient.cpp
)

# include directories
include_directories(
   include
   ${TESTS_INCLUDE_DIR}
   ${CMAKE_CURRENT_BINARY_DIR}
   ${CORE_SOURCE_DIR}/include
   ${SHARED_CORE_SOURCE_DIR}/include
   ${JOB_LAUNCHER_SOURCE_DIR}/include
   ${JOB_LAUNCHER_CLIENT_SOURCE_DIR}/include
   ${EXT_SOURCE_DIR}
)

# define executable
add_stripped_executable(rstudio-kubernetes-launcher KubernetesLauncherMain.cpp
   ${KUBERNETES_LAUNCHER_SOURCE_FILES}
   ${KUBERNETES_LAUNCHER_HEADER_FILES}
)

# link dependencies
target_link_libraries(rstudio-kubernetes-launcher
   rstudio-core
   rstudio-launcher-lib
   rstudio-launcher-impls-lib
   ${CRASHPAD_LIBRARIES}
)

# install binary
install(TARGETS rstudio-kubernetes-launcher DESTINATION ${RSTUDIO_INSTALL_BIN})

# define executable (for running unit tests)
if (RSTUDIO_UNIT_TESTS_ENABLED)

   file(GLOB_RECURSE KUBERNETES_LAUNCHER_TEST_FILES "tests/*Tests.cpp")

   add_executable(kubernetes-launcher-tests
      tests/TestMain.cpp
      ${KUBERNETES_LAUNCHER_SOURCE_FILES}
      ${KUBERNETES_LAUNCHER_TEST_FILES}
      ${CORE_HEADER_FILES}
   )

   target_link_libraries(kubernetes-launcher-tests
      rstudio-core
      rstudio-launcher-lib
      rstudio-launcher-impls-lib
      rstudio-launcher-client-lib
   )
endif()

# subdir for utilities
add_subdirectory(utils)
