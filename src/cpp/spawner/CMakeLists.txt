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

# include files
file(GLOB_RECURSE SPAWNER_HEADER_FILES "include" "*.h*")

# lib source files
set (SPAWNER_LIB_SOURCE_FILES
   ConfigParams.cpp
   Util.cpp
   SpawnerConfig.cpp
   plugins/PluginHeartbeatTimer.cpp
   plugins/PluginMessage.cpp
   plugins/PluginMessageHandler.cpp
   plugins/PluginRequest.cpp
   plugins/PluginResponse.cpp
)

# exe source files
set (SPAWNER_EXE_SOURCE_FILES
   Routing.cpp
   SpawnerApi.cpp
   SpawnerServer.cpp
   plugins/Plugin.cpp
   plugins/PluginManager.cpp
)

# include directories
include_directories(
   ${SPAWNER_SOURCE_DIR}/include
   ${TESTS_INCLUDE_DIR}
   ${CMAKE_CURRENT_BINARY_DIR}
   ${CORE_SOURCE_DIR}/include
   ${SERVER_CORE_SOURCE_DIR}/include
)

# define static library
add_library(rstudio-spawner-lib STATIC ${SPAWNER_LIB_SOURCE_FILES} ${SPAWNER_HEADER_FILES})
target_link_libraries(rstudio-spawner-lib
   rstudio-core
   rstudio-server-core
)

# define executable
add_executable(rstudio-spawner SpawnerMain.cpp
                               ${SPAWNER_EXE_SOURCE_FILES}
                               ${SPAWNER_HEADER_FILES}
)

# add origin rpath for suse/sles
if(RSTUDIO_PACKAGE_VARIANT STREQUAL "SLES")
   set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
   set_target_properties(rstudio-spawner PROPERTIES
                         INSTALL_RPATH \$ORIGIN)
endif()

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

   target_link_libraries(spawner-tests
      rstudio-core
      rstudio-spawner-lib
   )
endif()

# impls project
add_subdirectory(impls)

# client project
add_subdirectory(client)

# utilities
add_subdirectory(utils)


# install configured admin script
set(SPAWNER_ADMIN_SCRIPT "extras/admin/rstudio-spawner.sh")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${SPAWNER_ADMIN_SCRIPT}.in
              ${CMAKE_CURRENT_BINARY_DIR}/${SPAWNER_ADMIN_SCRIPT})
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${SPAWNER_ADMIN_SCRIPT}
                DESTINATION ${RSTUDIO_INSTALL_BIN})

# install configured debian init.d script
set(SPAWNER_INITD_DEBIAN_DIR "extras/init.d/debian")
set(SPAWNER_INITD_DEBIAN_SCRIPT "${SPAWNER_INITD_DEBIAN_DIR}/rstudio-spawner")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${SPAWNER_INITD_DEBIAN_SCRIPT}.in
              ${CMAKE_CURRENT_BINARY_DIR}/${SPAWNER_INITD_DEBIAN_SCRIPT})
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${SPAWNER_INITD_DEBIAN_SCRIPT}
       DESTINATION ${SPAWNER_INITD_DEBIAN_DIR})

# install configured redhat init.d script
set(SPAWNER_INITD_REDHAT_DIR "extras/init.d/redhat")
set(SPAWNER_INITD_REDHAT_SCRIPT "${SPAWNER_INITD_REDHAT_DIR}/rstudio-spawner")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${SPAWNER_INITD_REDHAT_SCRIPT}.in
              ${CMAKE_CURRENT_BINARY_DIR}/${SPAWNER_INITD_REDHAT_SCRIPT})
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${SPAWNER_INITD_REDHAT_SCRIPT}
       DESTINATION ${SPAWNER_INITD_REDHAT_DIR})

# install configured suse init.d script
set(SPAWNER_INITD_SUSE_DIR "extras/init.d/suse")
set(SPAWNER_INITD_SUSE_SCRIPT "${SPAWNER_INITD_SUSE_DIR}/rstudio-spawner")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${SPAWNER_INITD_SUSE_SCRIPT}.in
              ${CMAKE_CURRENT_BINARY_DIR}/${SPAWNER_INITD_SUSE_SCRIPT})
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${SPAWNER_INITD_SUSE_SCRIPT}
       DESTINATION ${SPAWNER_INITD_SUSE_DIR})

# install configured upstart profile
set(SPAWNER_UPSTART_DIR "extras/upstart")
set(SPAWNER_UPSTART_PROFILE "${SPAWNER_UPSTART_DIR}/rstudio-spawner.conf")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${SPAWNER_UPSTART_PROFILE}.in
              ${CMAKE_CURRENT_BINARY_DIR}/${SPAWNER_UPSTART_PROFILE})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${SPAWNER_UPSTART_PROFILE}
       DESTINATION ${SPAWNER_UPSTART_DIR})
set(SPAWNER_UPSTART_PROFILE_REDHAT "${SPAWNER_UPSTART_DIR}/rstudio-spawner.redhat.conf")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${SPAWNER_UPSTART_PROFILE_REDHAT}.in
              ${CMAKE_CURRENT_BINARY_DIR}/${SPAWNER_UPSTART_PROFILE_REDHAT})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${SPAWNER_UPSTART_PROFILE_REDHAT}
       DESTINATION ${SPAWNER_UPSTART_DIR})

# install configured systemd profile
set(SPAWNER_SYSTEMD_DIR "extras/systemd")
set(SPAWNER_SYSTEMD_PROFILE "${SPAWNER_SYSTEMD_DIR}/rstudio-spawner.service")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${SPAWNER_SYSTEMD_PROFILE}.in
              ${CMAKE_CURRENT_BINARY_DIR}/${SPAWNER_SYSTEMD_PROFILE})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${SPAWNER_SYSTEMD_PROFILE}
       DESTINATION ${SPAWNER_SYSTEMD_DIR})
set(SPAWNER_SYSTEMD_PROFILE_REDHAT "${SPAWNER_SYSTEMD_DIR}/rstudio-spawner.redhat.service")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${SPAWNER_SYSTEMD_PROFILE_REDHAT}.in
              ${CMAKE_CURRENT_BINARY_DIR}/${SPAWNER_SYSTEMD_PROFILE_REDHAT})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${SPAWNER_SYSTEMD_PROFILE_REDHAT}
       DESTINATION ${SPAWNER_SYSTEMD_DIR})

# install default spawner.conf file
set(SPAWNER_CONF_DIR "extras/conf")
set(SPAWNER_NOTIFICATIONS_CONF_FILE "${SPAWNER_CONF_DIR}/spawner.conf")
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/${SPAWNER_NOTIFICATIONS_CONF_FILE}
       DESTINATION ${SPAWNER_CONF_DIR})
