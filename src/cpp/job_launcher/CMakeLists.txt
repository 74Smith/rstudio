#
# CMakeLists.txt
#
# Copyright (C) 2017-19 by RStudio, Inc.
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

project (JOB_LAUNCHER)

# include files
file(GLOB_RECURSE JOB_LAUNCHER_HEADER_FILES "include" "*.h*")

# lib source files
set (JOB_LAUNCHER_LIB_SOURCE_FILES
   ConfigParams.cpp
   Util.cpp
   LauncherConfig.cpp
   LauncherCommandLineOptions.cpp
   plugins/PluginHeartbeatTimer.cpp
   plugins/PluginMessage.cpp
   plugins/PluginMessageHandler.cpp
   plugins/PluginRequest.cpp
   plugins/PluginResponse.cpp
)

# exe source files
set (JOB_LAUNCHER_EXE_SOURCE_FILES
   Routing.cpp
   LauncherApi.cpp
   LauncherServer.cpp
   plugins/Plugin.cpp
   plugins/PluginManager.cpp
)

# include directories
include_directories(
   ${JOB_LAUNCHER_SOURCE_DIR}/include
   ${TESTS_INCLUDE_DIR}
   ${EXT_SOURCE_DIR}
   ${CMAKE_CURRENT_BINARY_DIR}
   ${CORE_SOURCE_DIR}/include
   ${SHARED_CORE_SOURCE_DIR}/include
   ${SERVER_CORE_SOURCE_DIR}/include
)

# define static library
add_library(rstudio-launcher-lib STATIC ${JOB_LAUNCHER_LIB_SOURCE_FILES} ${JOB_LAUNCHER_HEADER_FILES})
target_link_libraries(rstudio-launcher-lib
   rstudio-core
   rstudio-server-core
)

# define executable
add_stripped_executable(rstudio-launcher LauncherMain.cpp
                               ${JOB_LAUNCHER_EXE_SOURCE_FILES}
                               ${JOB_LAUNCHER_HEADER_FILES}
)

# add origin rpath for suse/sles
if(RSTUDIO_PACKAGE_VARIANT STREQUAL "SLES")
   set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
   set_target_properties(rstudio-launcher PROPERTIES
                         INSTALL_RPATH \$ORIGIN)
endif()

# link dependencies
target_link_libraries(rstudio-launcher
   rstudio-core
   rstudio-launcher-lib
   ${CRASHPAD_LIBRARIES}
)

# install binary
install(TARGETS rstudio-launcher DESTINATION ${RSTUDIO_INSTALL_BIN})

# define executable (for running unit tests)
if (RSTUDIO_UNIT_TESTS_ENABLED)

   file(GLOB_RECURSE JOB_LAUNCHER_TEST_FILES "tests/*Tests.cpp")

   add_executable(launcher-tests
      tests/TestMain.cpp
      tests/PluginManagerSingleton.cpp
      ${JOB_LAUNCHER_EXE_SOURCE_FILES}
      ${JOB_LAUNCHER_TEST_FILES}
      ${CORE_HEADER_FILES}
   )

   target_link_libraries(launcher-tests
      rstudio-core
      rstudio-launcher-lib
   )
endif()

# impls project
add_subdirectory(impls)

# client project
add_subdirectory(client)

# utilities
add_subdirectory(utils)


# install configured admin script
set(LAUNCHER_ADMIN_SCRIPT "extras/admin/rstudio-launcher.sh")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${LAUNCHER_ADMIN_SCRIPT}.in
              ${CMAKE_CURRENT_BINARY_DIR}/${LAUNCHER_ADMIN_SCRIPT})
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${LAUNCHER_ADMIN_SCRIPT}
                DESTINATION ${RSTUDIO_INSTALL_BIN})

# install configured debian init.d script
set(LAUNCHER_INITD_DEBIAN_DIR "extras/init.d/debian")
set(LAUNCHER_INITD_DEBIAN_SCRIPT "${LAUNCHER_INITD_DEBIAN_DIR}/rstudio-launcher")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${LAUNCHER_INITD_DEBIAN_SCRIPT}.in
              ${CMAKE_CURRENT_BINARY_DIR}/${LAUNCHER_INITD_DEBIAN_SCRIPT})
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${LAUNCHER_INITD_DEBIAN_SCRIPT}
       DESTINATION ${LAUNCHER_INITD_DEBIAN_DIR})

# install configured redhat init.d script
set(LAUNCHER_INITD_REDHAT_DIR "extras/init.d/redhat")
set(LAUNCHER_INITD_REDHAT_SCRIPT "${LAUNCHER_INITD_REDHAT_DIR}/rstudio-launcher")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${LAUNCHER_INITD_REDHAT_SCRIPT}.in
              ${CMAKE_CURRENT_BINARY_DIR}/${LAUNCHER_INITD_REDHAT_SCRIPT})
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${LAUNCHER_INITD_REDHAT_SCRIPT}
       DESTINATION ${LAUNCHER_INITD_REDHAT_DIR})

# install configured suse init.d script
set(LAUNCHER_INITD_SUSE_DIR "extras/init.d/suse")
set(LAUNCHER_INITD_SUSE_SCRIPT "${LAUNCHER_INITD_SUSE_DIR}/rstudio-launcher")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${LAUNCHER_INITD_SUSE_SCRIPT}.in
              ${CMAKE_CURRENT_BINARY_DIR}/${LAUNCHER_INITD_SUSE_SCRIPT})
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${LAUNCHER_INITD_SUSE_SCRIPT}
       DESTINATION ${LAUNCHER_INITD_SUSE_DIR})

# install configured upstart profile
set(LAUNCHER_UPSTART_DIR "extras/upstart")
set(LAUNCHER_UPSTART_PROFILE "${LAUNCHER_UPSTART_DIR}/rstudio-launcher.conf")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${LAUNCHER_UPSTART_PROFILE}.in
              ${CMAKE_CURRENT_BINARY_DIR}/${LAUNCHER_UPSTART_PROFILE})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${LAUNCHER_UPSTART_PROFILE}
       DESTINATION ${LAUNCHER_UPSTART_DIR})
set(LAUNCHER_UPSTART_PROFILE_REDHAT "${LAUNCHER_UPSTART_DIR}/rstudio-launcher.redhat.conf")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${LAUNCHER_UPSTART_PROFILE_REDHAT}.in
              ${CMAKE_CURRENT_BINARY_DIR}/${LAUNCHER_UPSTART_PROFILE_REDHAT})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${LAUNCHER_UPSTART_PROFILE_REDHAT}
       DESTINATION ${LAUNCHER_UPSTART_DIR})

# install configured systemd profile
set(LAUNCHER_SYSTEMD_DIR "extras/systemd")
set(LAUNCHER_SYSTEMD_PROFILE "${LAUNCHER_SYSTEMD_DIR}/rstudio-launcher.service")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${LAUNCHER_SYSTEMD_PROFILE}.in
              ${CMAKE_CURRENT_BINARY_DIR}/${LAUNCHER_SYSTEMD_PROFILE})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${LAUNCHER_SYSTEMD_PROFILE}
       DESTINATION ${LAUNCHER_SYSTEMD_DIR})
set(LAUNCHER_SYSTEMD_PROFILE_REDHAT "${LAUNCHER_SYSTEMD_DIR}/rstudio-launcher.redhat.service")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${LAUNCHER_SYSTEMD_PROFILE_REDHAT}.in
              ${CMAKE_CURRENT_BINARY_DIR}/${LAUNCHER_SYSTEMD_PROFILE_REDHAT})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${LAUNCHER_SYSTEMD_PROFILE_REDHAT}
       DESTINATION ${LAUNCHER_SYSTEMD_DIR})

# install default launcher.conf file
set(LAUNCHER_CONF_DIR "extras/conf")
set(LAUNCHER_NOTIFICATIONS_CONF_FILE "${LAUNCHER_CONF_DIR}/launcher.conf")
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/${LAUNCHER_NOTIFICATIONS_CONF_FILE}
       DESTINATION ${LAUNCHER_CONF_DIR})
