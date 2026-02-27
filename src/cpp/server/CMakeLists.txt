#
# CMakeLists.txt
#
# Copyright (C) 2022 by Posit Software, PBC
#
# Unless you have received this program directly from Posit Software pursuant
# to the terms of a commercial license agreement with Posit Software, then
# this program is licensed to you under the terms of version 3 of the
# GNU Affero General Public License. This program is distributed WITHOUT
# ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
# MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
# AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
#
#

project (SERVER)

add_subdirectory(pam)

# Include module for standard install dirs; used by PandocMan
include(GNUInstallDirs)

# include files
file(GLOB_RECURSE SERVER_HEADER_FILES "*.h*")

# source files
set(SERVER_SOURCE_FILES
   DBActiveSessionStorage.cpp
   DBActiveSessionsStorage.cpp
   DBSessionStoragePolicy.cpp
   ServerBrowser.cpp
   ServerErrorCategory.cpp
   ServerEval.cpp
   ServerEnvVars.cpp
   ServerInitLocalStream.cpp
   ServerLoginPages.cpp
   ServerLogVars.cpp
   ServerMainOverlay.cpp
   ServerMeta.cpp
   ServerMetrics.cpp
   ServerOffline.cpp
   ServerOptions.cpp
   ServerOptionsOverlay.cpp
   ServerPAMAuth.cpp
   ServerPAMAuthOverlay.cpp
   ServerProcessSupervisor.cpp
   ServerREnvironment.cpp
   ServerXdgVars.cpp
   auth/ServerAuthHandler.cpp
   auth/ServerAuthHandlerOverlay.cpp
   auth/ServerAuthCommon.cpp
   auth/ServerSecureUriHandler.cpp
   auth/ServerValidateUser.cpp
   session/ServerSessionProxy.cpp
   session/ServerSessionProxyOverlay.cpp
   session/ServerSessionRpc.cpp
   session/ServerSessionRpcOverlay.cpp
   session/SessionRefreshTokenManager.cpp
   session/RefreshTokenStore.cpp
   session/ServerSessionManager.cpp
   session/ServerSessionMetadataRpc.cpp
   session/ServerSessionMetadataRpcOverlay.cpp
   ${CMAKE_CURRENT_BINARY_DIR}/ServerAddins.cpp
)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/admin_ui/AdminUiVars.hpp.in
               ${CMAKE_CURRENT_SOURCE_DIR}/admin_ui/AdminUiVars.hpp)

# Generate ConfigTypes files from schema
add_custom_command(
   OUTPUT ${CMAKE_CURRENT_SOURCE_DIR}/admin_ui/ConfigTypes.gen.hpp
          ${CMAKE_CURRENT_SOURCE_DIR}/admin_ui/ConfigTypes.gen.cpp
   COMMAND ${CMAKE_COMMAND} -E echo "Generating C++ config types..."
   COMMAND ${CMAKE_BINARY_DIR}/src/go/admin_ui_cpp_gen/admin-ui-cpp-gen ${CMAKE_CURRENT_SOURCE_DIR}/admin_ui
   DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../../go/admin_ui/schema/schema.json
           ${CMAKE_CURRENT_SOURCE_DIR}/../../go/admin_ui_cpp_gen/main.go
           admin-ui-cpp-gen
   WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
   COMMENT "Generating C++ config types from schema"
   VERBATIM
)

# Ensure the generator is built before we try to use it
add_custom_target(admin-ui-cpp-gen-target
   DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/admin_ui/ConfigTypes.gen.hpp
           ${CMAKE_CURRENT_SOURCE_DIR}/admin_ui/ConfigTypes.gen.cpp
)

# pro source files
set(SERVER_SOURCE_FILES ${SERVER_SOURCE_FILES}
   JobLauncherVerification.cpp
   ServerAcls.cpp
   ServerActivation.cpp
   ServerAdmin.cpp
   ServerDistributedEvents.cpp
   ServerHealthCheck.cpp
   ServerMetricsOverlay.cpp
   ServerMonitor.cpp
   ServerMultiSession.cpp
   ServerNginx.cpp
   ServerOptionsOverlay.gen.cpp
   ServerPasswordManager.cpp
   ServerProcessMonitor.cpp
   ServerPyVersions.cpp
   proxied_auth/ServerProxyAuth.cpp
   ServerRVersions.cpp
   ServerSessionExec.cpp
   ServerSharedStorage.cpp
   ServerUserProfiles.cpp
   ServerSessionCollabEdit.cpp
   ServerSessionLauncher.cpp
   ServerXdgVars.cpp
   ServerJobLauncher.cpp
   ServerJobLauncherRpc.cpp
   ServerJobLauncherParams.cpp
   admin_ui/AdminUi.cpp
   admin_ui/ConfigTypes.gen.cpp
   admin_ui/ConfigTypesErrors.cpp
   admin_ui/ValidationErrors.cpp
   audited_jobs/AuditedJobStore.cpp
   audited_jobs/AuditDetailsStore.cpp
   audited_jobs/AuditedJobsRpc.cpp
   audited_jobs/JobJsonBuilder.cpp
   audited_jobs/OutputFileStorage.cpp
   audited_jobs/ServerAuditedJobs.cpp
   ppm/PPMClient.cpp
   auth/ServerAuthHandlerOverlay.cpp
   auth/ServerLoginStateStore.cpp
   code_server/CodeServer.cpp
   code_server/CodeServerDb.cpp
   code_server/CodeServerProduct.cpp
   code_server/CodeServerRpc.cpp
   databricks/ServerDatabricksAuth.cpp
   databricks/DatabricksConfig.cpp
   external_apps/AppRoles.cpp
   external_apps/AppRolesRpc.cpp
   external_apps/ServerAppRoles.cpp
   gatekeeper/FeatureGating.cpp
   gatekeeper/Gatekeeper.cpp
   gatekeeper/feature_gates/FeatureGate.cpp
   gatekeeper/feature_gates/AuditedJobsGate.cpp
   gatekeeper/feature_gates/AuditRConsoleGate.cpp
   gatekeeper/feature_gates/AuditRSessionsGate.cpp
   gatekeeper/feature_gates/DatabricksGate.cpp
   gatekeeper/feature_gates/DelegatedCredentialsGate.cpp
   gatekeeper/feature_gates/GraphiteGate.cpp
   gatekeeper/feature_gates/LoadBalancingGate.cpp
   gatekeeper/feature_gates/MonitorGate.cpp
   gatekeeper/feature_gates/OffHostExecutionGate.cpp
   gatekeeper/feature_gates/WorkbenchApiGate.cpp
   job_launcher/ConfigParams.cpp
   job_launcher/Job.cpp
   job_launcher/LauncherClient.cpp
   job_launcher/LauncherConfig.cpp
   job_launcher/LauncherConfigValidator.cpp
   jupyter/Jupyter.cpp
   jupyter/JupyterOptions.cpp
   load_balancer/CityHash.cpp
   load_balancer/Common.cpp
   load_balancer/Config.cpp
   load_balancer/LauncherLoadBalancer.cpp
   load_balancer/LoadBalancer.cpp
   load_balancer/LoadBalancerDb.cpp
   load_balancer/NodeResolver.cpp
   load_balancer/NodeBroadcaster.cpp
   load_balancer/NodeSelector.cpp
   load_balancer/NodeStatus.cpp
   load_balancer/SessionProxy.cpp
   oauth_integrations/CustomOauth.cpp
   oauth_integrations/ServerOauthIntegrations.cpp
   openid_auth/OAuthRedirectHandler.cpp
   openid_auth/OAuthUtils.cpp
   openid_auth/ServerOpenIDAuth.cpp
   openid_auth/TokenStore.cpp
   positron/Positron.cpp
   positron/PositronDb.cpp
   positron/PositronOptions.cpp
   snowflake/ServerSnowflakeAuth.cpp
   snowflake/SnowflakeApiClient.cpp
   snowflake/SnowflakeConfig.cpp
   session/ServerSessionProjectStorage.cpp
   auth/api/AuthTokenStore.cpp
   user_service/NssConfig.cpp
   user_service/scim/ScimClient.cpp
   user_service/scim/ScimClientErrors.cpp
   user_service/UserService.cpp
   user_service/UserServiceProcessOptions.cpp
   migrate/DbMigrate.cpp
   migrate/DbMigrateProcessOptions.cpp
   auth/api/TokenService.cpp
   auth/api/TokenFile.cpp
   saml_auth/ServerSAMLAuth.cpp
   vscode/VSCode.cpp
   vscode/VSCodeDb.cpp
   vscode/VSCodeOptions.cpp
   workbench-api/WorkbenchApi.cpp
   workbench-api/VersionEndpoint.cpp
   workbench-api/GetComputeEnvsApi.cpp
   workbench-api/GetHistoricalSessionApi.cpp
   workbench-api/GetSessionApi.cpp
   workbench-api/LaunchSessionApi.cpp
   workbench-api/LaunchJobApi.cpp
   workbench-api/LaunchAuditedJobApi.cpp
   workbench-api/StopSessionApi.cpp
   workbench-api/StopAuditedJobApi.cpp
   workbench-api/StopJobApi.cpp
   runtimes/RuntimeJson.cpp
   runtimes/RuntimeStore.cpp
   runtimes/RuntimesRpc.cpp
   workbench-api/GetAuditedJobOutputApi.cpp
   workbench-api/GetJobOutputApi.cpp
   workbench-api/GetAuditedJobDetailsApi.cpp
   workbench-api/GetUsersApi.cpp
   workbench-api/ResumeSessionApi.cpp
   workbench-api/CloseProjectApi.cpp
   workspaces/Workspaces.cpp
)

# define core include dirs
set(CORE_INCLUDE_DIRS
    ${CORE_SOURCE_DIR}/include
    ${SERVER_CORE_SOURCE_DIR}/include
)

# include addins
if(RSTUDIO_ADDINS_PATH)
   # search for addins (then remove special core directory)
   file(GLOB RSTUDIO_ADDINS ${RSTUDIO_ADDINS_PATH}/*)
   list(REMOVE_ITEM RSTUDIO_ADDINS "core")

   # incorporate all addins found
   foreach(RSTUDIO_ADDIN ${RSTUDIO_ADDINS})
      set(SERVER_ADDIN_PATH  ${RSTUDIO_ADDIN}/server)
      if(EXISTS ${SERVER_ADDIN_PATH})
          # glob the addin header, source, and template files
         file(GLOB_RECURSE ADDIN_HEADER_FILES "${SERVER_ADDIN_PATH}/*.h*")
         list(APPEND SERVER_HEADER_FILES ${ADDIN_HEADER_FILES})
         file(GLOB_RECURSE ADDIN_SOURCE_FILES "${SERVER_ADDIN_PATH}/*.c*")
         list(APPEND SERVER_SOURCE_FILES ${ADDIN_SOURCE_FILES})
         file(GLOB_RECURSE ADDIN_TEMPLATE_FILES "${SERVER_ADDIN_PATH}/templates/*")
         list(APPEND SERVER_ADDIN_TEMPLATE_FILES ${ADDIN_TEMPLATE_FILES})
         # generate an initialize call for the addin
         get_filename_component(ADDIN_NAME ${RSTUDIO_ADDIN} NAME)
         set(SERVER_ADDIN_DECLARATIONS
            "${SERVER_ADDIN_DECLARATIONS}namespace ${ADDIN_NAME} { Error initialize(); }\n" )
         set(SERVER_ADDIN_INITIALIZATIONS
            "${SERVER_ADDIN_INITIALIZATIONS}(${ADDIN_NAME}::initialize) ")
      endif()
   endforeach()

   # add to core include dirs if appropriate
   set(CORE_ADDINS_INCLUDE_DIR ${RSTUDIO_ADDINS_PATH}/core/include)
   if(EXISTS ${CORE_ADDINS_INCLUDE_DIR})
      list(APPEND CORE_INCLUDE_DIRS ${CORE_ADDINS_INCLUDE_DIR})
   endif()

endif()

# always configure the addins bootstrap file
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/ServerAddins.cpp.in
               ${CMAKE_CURRENT_BINARY_DIR}/ServerAddins.cpp)

# configure template files into the www directory
foreach(SERVER_ADDIN_TEMPLATE_FILE ${SERVER_ADDIN_TEMPLATE_FILES})
   get_filename_component(TEMPLATE_FILE_NAME ${SERVER_ADDIN_TEMPLATE_FILE} NAME)
   configure_file(${SERVER_ADDIN_TEMPLATE_FILE}
                  "${CMAKE_CURRENT_SOURCE_DIR}/../../gwt/www/templates/addins/${TEMPLATE_FILE_NAME}"
                  COPYONLY)
endforeach()


# generate config file
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/server-config.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/server-config.h)

# required on Fedora for dynamic library-related code to compile
if(NOT APPLE)
   find_library(DL_LIBRARIES dl)
endif()

# include directories and libraries
set(SERVER_SYSTEM_LIBRARIES ${DL_LIBRARIES})

if(APPLE)
   find_package(OpenSSL REQUIRED QUIET)
   list(APPEND SERVER_SYSTEM_LIBRARIES ${OPENSSL_LIBRARIES})
   list(APPEND CORE_INCLUDE_DIRS ${OPENSSL_INCLUDE_DIR})
endif()

# set include directories
include_directories(
   include
   ${CMAKE_CURRENT_BINARY_DIR}
   ${Boost_INCLUDE_DIRS}
   ${SERVER_SYSTEM_INCLUDE_DIRS}
   ${CORE_INCLUDE_DIRS}
   ${MONITOR_SOURCE_DIR}/include
   ${EXT_SOURCE_DIR}
   ${prometheus-cpp_BINARY_DIR}/core/include # for generated headers
   ${prometheus-cpp_SOURCE_DIR}/core/include
   ${ACLS_SOURCE_DIR}/include
   ${SESSION_SOURCE_DIR}/include
   ${SHARED_CORE_SOURCE_DIR}/include
   ${JOB_LAUNCHER_SOURCE_DIR}/include
   ${JOB_LAUNCHER_IMPLS_SOURCE_DIR}/include
   ${JOB_LAUNCHER_CLIENT_SOURCE_DIR}/include
   ${TESTS_INCLUDE_DIR}
)

# define executable
add_stripped_executable(rserver ServerMain.cpp ${SERVER_SOURCE_FILES} ${SERVER_HEADER_FILES})

# ensure config types are generated before building rserver
add_dependencies(rserver admin-ui-cpp-gen-target)

# set link dependencies
target_link_libraries(rserver
   rstudio-core
   rstudio-server-core
   rstudio-monitor
   prometheus-cpp::core
   ${SOCI_LIBRARIES}
   ${SERVER_SYSTEM_LIBRARIES}
)

# install binary
install(TARGETS rserver DESTINATION ${RSTUDIO_INSTALL_BIN})

# set up to create a global theme directory for server installs.
set (RSERVER_THEME_README "themes/README.md")
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_THEME_README}"
               "${CMAKE_CURRENT_BINARY_DIR}/extras/${RSERVER_THEME_README}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/extras/${RSERVER_THEME_README}"
       DESTINATION "extras/themes")

# do the same for fonts
set (RSERVER_FONT_README "fonts/README.md")
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_FONT_README}"
               "${CMAKE_CURRENT_BINARY_DIR}/extras/${RSERVER_FONT_README}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/extras/${RSERVER_FONT_README}"
       DESTINATION "extras/fonts")

# install db migration scripts
file(GLOB DB_MIGRATION_FILES_SQL "db/*.sql")
file(GLOB DB_MIGRATION_FILES_SQLITE "db/*.sqlite")
file(GLOB DB_MIGRATION_FILES_POSTGRESQL "db/*.postgresql")
install(FILES ${DB_MIGRATION_FILES_SQL} ${DB_MIGRATION_FILES_SQLITE} ${DB_MIGRATION_FILES_POSTGRESQL}
        DESTINATION "db")

# install audit db migration scripts
file(GLOB AUDIT_DB_MIGRATION_FILES_SQL "db/audit/*.sql")
file(GLOB AUDIT_DB_MIGRATION_FILES_SQLITE "db/audit/*.sqlite")
file(GLOB AUDIT_DB_MIGRATION_FILES_POSTGRESQL "db/audit/*.postgresql")
install(FILES ${AUDIT_DB_MIGRATION_FILES_SQL} ${AUDIT_DB_MIGRATION_FILES_SQLITE} ${AUDIT_DB_MIGRATION_FILES_POSTGRESQL}
        DESTINATION "db/audit")

# install db migration utility
set(DB_MIGRATE_SCRIPT "db/migrate.sh")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${DB_MIGRATE_SCRIPT}.in
               ${CMAKE_CURRENT_BINARY_DIR}/${DB_MIGRATE_SCRIPT} @ONLY)
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${DB_MIGRATE_SCRIPT}
                  DESTINATION ${RSTUDIO_INSTALL_BIN})

# install default database.conf file
set(RSERVER_CONF_DIR "extras/conf")
set(RSERVER_DATABASE_CONF_FILE "${RSERVER_CONF_DIR}/database.conf")
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_DATABASE_CONF_FILE}
        DESTINATION ${RSERVER_CONF_DIR})

# install default audit-database.conf file
set(RSERVER_AUDIT_DATABASE_CONF_FILE "${RSERVER_CONF_DIR}/audit-database.conf")
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_AUDIT_DATABASE_CONF_FILE}
        DESTINATION ${RSERVER_CONF_DIR})

if (UNIX AND NOT APPLE)
   # install configured admin script
   set(RSERVER_ADMIN_SCRIPT "extras/admin/rstudio-server")
   configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_ADMIN_SCRIPT}.in
                  ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_ADMIN_SCRIPT})
   install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_ADMIN_SCRIPT}
                    DESTINATION ${RSTUDIO_INSTALL_BIN})

   # install configured debian init.d script
   set(RSERVER_INITD_DEBIAN_DIR "extras/init.d/debian")
   set(RSERVER_INITD_DEBIAN_SCRIPT "${RSERVER_INITD_DEBIAN_DIR}/rstudio-server")
   configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_INITD_DEBIAN_SCRIPT}.in
                  ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_INITD_DEBIAN_SCRIPT})
   install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_INITD_DEBIAN_SCRIPT}
           DESTINATION ${RSERVER_INITD_DEBIAN_DIR})

   # install configured redhat init.d script
   set(RSERVER_INITD_REDHAT_DIR "extras/init.d/redhat")
   set(RSERVER_INITD_REDHAT_SCRIPT "${RSERVER_INITD_REDHAT_DIR}/rstudio-server")
   configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_INITD_REDHAT_SCRIPT}.in
                  ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_INITD_REDHAT_SCRIPT})
   install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_INITD_REDHAT_SCRIPT}
           DESTINATION ${RSERVER_INITD_REDHAT_DIR})

   # install configured suse init.d script
   set(RSERVER_INITD_SUSE_DIR "extras/init.d/suse")
   set(RSERVER_INITD_SUSE_SCRIPT "${RSERVER_INITD_SUSE_DIR}/rstudio-server")
   configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_INITD_SUSE_SCRIPT}.in
                  ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_INITD_SUSE_SCRIPT})
   install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_INITD_SUSE_SCRIPT}
           DESTINATION ${RSERVER_INITD_SUSE_DIR})

   # install pam profile
   set(RSERVER_PAM_DIR "extras/pam")
   set(RSERVER_PAM_PROFILE "${RSERVER_PAM_DIR}/rstudio")
   install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_PAM_PROFILE}
           DESTINATION ${RSERVER_PAM_DIR})

   # install grafana dashboards
   set(RSERVER_GRAFANA_DIR "extras/grafana")
   set(RSERVER_GRAFANA_DASHBOARD "${RSERVER_GRAFANA_DIR}/workbench-dashboard.json")
   install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_GRAFANA_DASHBOARD}
           DESTINATION ${RSERVER_GRAFANA_DIR})

   # install configured upstart profile
   set(RSERVER_UPSTART_DIR "extras/upstart")
   set(RSERVER_UPSTART_PROFILE "${RSERVER_UPSTART_DIR}/rstudio-server.conf")
   configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_UPSTART_PROFILE}.in
                  ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_UPSTART_PROFILE})
   install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_UPSTART_PROFILE}
           DESTINATION ${RSERVER_UPSTART_DIR})
   set(RSERVER_UPSTART_PROFILE_REDHAT "${RSERVER_UPSTART_DIR}/rstudio-server.redhat.conf")
   configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_UPSTART_PROFILE_REDHAT}.in
                  ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_UPSTART_PROFILE_REDHAT})
   install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_UPSTART_PROFILE_REDHAT}
           DESTINATION ${RSERVER_UPSTART_DIR})

   # install configured systemd profile
   set(RSERVER_SYSTEMD_DIR "extras/systemd")
   set(RSERVER_SYSTEMD_PROFILE "${RSERVER_SYSTEMD_DIR}/rstudio-server.service")
   configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_SYSTEMD_PROFILE}.in
                  ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_SYSTEMD_PROFILE})
   install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_SYSTEMD_PROFILE}
           DESTINATION ${RSERVER_SYSTEMD_DIR})
   set(RSERVER_SYSTEMD_PROFILE_REDHAT "${RSERVER_SYSTEMD_DIR}/rstudio-server.redhat.service")
   configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_SYSTEMD_PROFILE_REDHAT}.in
                  ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_SYSTEMD_PROFILE_REDHAT})
   install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_SYSTEMD_PROFILE_REDHAT}
           DESTINATION ${RSERVER_SYSTEMD_DIR})

   # install default rserver.conf file
   set(RSERVER_RSERVER_CONF_FILE "${RSERVER_CONF_DIR}/rserver.conf")
   install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_RSERVER_CONF_FILE}
           DESTINATION ${RSERVER_CONF_DIR})

   #install default jupyter.conf file
   set(RSERVER_JUPYTER_CONF_FILE "${RSERVER_CONF_DIR}/jupyter.conf")
   install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_JUPYTER_CONF_FILE}
           DESTINATION ${RSERVER_CONF_DIR})

   # install default notifications.conf file
   set(RSERVER_NOTIFICATIONS_CONF_FILE "${RSERVER_CONF_DIR}/notifications.conf")
   install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_NOTIFICATIONS_CONF_FILE}
           DESTINATION ${RSERVER_CONF_DIR})

   # install default logging.conf file
   set(RSERVER_LOGGING_CONF_FILE "${RSERVER_CONF_DIR}/logging.conf")
   install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_LOGGING_CONF_FILE}
           DESTINATION ${RSERVER_CONF_DIR})

   # install default r-versions file
   set (RSERVER_R_VERSIONS_FILE "${RSERVER_CONF_DIR}/r-versions")
   install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_R_VERSIONS_FILE}
           DESTINATION ${RSERVER_CONF_DIR})

   # install default vscode.extensions.conf file
   set (RSERVER_VSCODE_EXT_FILE "${RSERVER_CONF_DIR}/vscode.extensions.conf")
   install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_VSCODE_EXT_FILE}
           DESTINATION ${RSERVER_CONF_DIR})

   # install default positron config files
   set (RSERVER_POSITRON_USER_SETTINGS "${RSERVER_CONF_DIR}/positron-user-settings.json")
   install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_POSITRON_USER_SETTINGS}
           DESTINATION ${RSERVER_CONF_DIR})

   set (RSERVER_POSITRON_CONFIG "${RSERVER_CONF_DIR}/positron.conf")
   install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_POSITRON_CONFIG}
           DESTINATION ${RSERVER_CONF_DIR})

   # rstudio-server man page
   if(RSTUDIO_DEVELOPMENT_BUILD OR RSTUDIO_CONFIG_SESSION_ONLY)
      set(RSTUDIO_INSTALL_MANUALS FALSE)
   else()
      set(RSTUDIO_INSTALL_MANUALS TRUE)
   endif()

   if (RSTUDIO_INSTALL_MANUALS)

      # add internal copy of pandoc to CMAKE find_program search path (so add_pandoc_man can find it)
      if(EXISTS "${RSTUDIO_TOOLS_ROOT}/pandoc/${PANDOC_VERSION}")
         set(CMAKE_PROGRAM_PATH "${RSTUDIO_TOOLS_ROOT}/pandoc/${PANDOC_VERSION}")
         message(STATUS "Generating man pages using Pandoc from ${CMAKE_PROGRAM_PATH} (tool root)")
      else()
         set(CMAKE_PROGRAM_PATH "${RSTUDIO_DEPENDENCIES_DIR}/pandoc/${PANDOC_VERSION}")
         message(STATUS "Generating man pages using Pandoc from ${CMAKE_PROGRAM_PATH} (dependency root)")
      endif()

      # prepare and install man page
      include(PandocMan)
      add_pandoc_man("${CMAKE_CURRENT_SOURCE_DIR}/extras/man/rstudio-server.8.md")

   endif()

elseif(APPLE)

   # install configured admin script
  set(RSERVER_ADMIN_SCRIPT "extras/admin/rstudio-server")
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_ADMIN_SCRIPT}.mac.in
                 ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_ADMIN_SCRIPT})
  install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_ADMIN_SCRIPT}
                   DESTINATION ${RSTUDIO_INSTALL_BIN})

  # install configured launchd plist for mac
  set(RSERVER_LAUNCHD_DIR "extras/launchd")
  set(RSERVER_LAUNCHD_PLIST "${RSERVER_LAUNCHD_DIR}/com.rstudio.launchd.rserver.plist")
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_LAUNCHD_PLIST}.in
                 ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_LAUNCHD_PLIST})
  install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${RSERVER_LAUNCHD_PLIST}
          DESTINATION ${RSERVER_LAUNCHD_DIR})

   # install pam profile
   set(RSERVER_PAM_DIR "extras/pam")
   set(RSERVER_PAM_PROFILE "${RSERVER_PAM_DIR}/mac/rstudio")
   install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/${RSERVER_PAM_PROFILE}
           DESTINATION ${RSERVER_PAM_DIR})

endif()

# add overlay if it exists
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/CMakeOverlay.txt")
   include(CMakeOverlay.txt)
endif()

# test files
if (RSTUDIO_UNIT_TESTS_ENABLED)
  # Use gtest from vendor directory
  set(GTEST_SOURCE_DIR ${CMAKE_SOURCE_DIR}/src/cpp/tests/cpp/tests/vendor/gtest)
  include_directories(${GTEST_SOURCE_DIR}/include)
  
  # Add Google Test if not already added
  if(NOT TARGET gtest)
     add_subdirectory(${GTEST_SOURCE_DIR} gtest-build EXCLUDE_FROM_ALL)
  endif()

  file(GLOB_RECURSE SERVER_DB_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} "${CMAKE_CURRENT_SOURCE_DIR}/db/*")
  foreach(SERVER_DB_FILE ${SERVER_DB_FILES})
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${SERVER_DB_FILE}
                   ${CMAKE_CURRENT_BINARY_DIR}/${SERVER_DB_FILE} COPYONLY)
  endforeach()

  set(SERVER_TEST_FILES
     DBActiveSessionStorageTests.cpp
     ServerEnvVarsTests.cpp
     admin_ui/ConfigTypesTests.cpp
     admin_ui/ConfigValuesTests.cpp
     auth/ServerLoginStateStoreTests.cpp
     session/SessionRefreshTokenManagerTests.cpp
     session/RefreshTokenStoreTests.cpp
     session/ServerSessionProjectStorageTests.cpp
     databricks/DatabricksConfigTests.cpp
     external_apps/AppRolesTests.cpp
     external_apps/AppRolesRpcTests.cpp
     gatekeeper/GatekeeperTests.cpp
     jupyter/JupyterTests.cpp
     oauth_integrations/CustomOauthTests.cpp
     oauth_integrations/ServerOauthIntegrationsTests.cpp
     openid_auth/OAuthRedirectHandlerTests.cpp
     openid_auth/OAuthUtilsTests.cpp
     openid_auth/TokenStoreTests.cpp
     snowflake/SnowflakeApiClientTests.cpp
     snowflake/SnowflakeConfigTests.cpp
     auth/api/AuthTokenStoreTests.cpp
     ppm/PPMClientTests.cpp
     user_service/NssConfigTests.cpp
     user_service/scim/ScimClientUserTests.cpp
     user_service/scim/ScimClientAuthTests.cpp
     user_service/scim/ScimClientGroupTests.cpp
     user_service/UserServiceProcessOptionsTests.cpp
     auth/api/TokenServiceRpcTests.cpp
     auth/api/TokenFileTests.cpp
     audited_jobs/AuditedJobStoreTests.cpp
     audited_jobs/AuditedJobsRpcTests.cpp
     audited_jobs/OutputFileStorageTests.cpp
     audited_jobs/JobJsonBuilderTests.cpp
     job_launcher/LauncherClientTests.cpp
     job_launcher/ServerJobLauncherTests.cpp
     load_balancer/LauncherLoadBalancerTests.cpp
     load_balancer/LoadBalancerTests.cpp
     load_balancer/NodeResolverTests.cpp
     load_balancer/NodeStatusTests.cpp
     runtimes/RuntimeJsonTests.cpp
     runtimes/RuntimeStoreTests.cpp
     vscode/VSCodeTests.cpp
     positron/PositronTests.cpp
     workbench-api/RootPrefixTests.cpp
     auth/ServerAuthHandlerOverlayTests.cpp
  )

  list(APPEND SERVER_SOURCE_FILES ${SERVER_TEST_FILES})

  add_executable(rserver-tests
     TestMain.cpp
     ${SERVER_TEST_FILES}
     ${SERVER_SOURCE_FILES}
     ${CORE_HEADER_FILES}
     ${SERVER_HEADER_FILES}
  )

  target_compile_definitions(rserver-tests PRIVATE RSTUDIO_UNIT_TESTS_ENABLED)

  target_link_libraries(rserver-tests
     rstudio-core
     rstudio-server-core
     rstudio-monitor
     prometheus-cpp::core
     gtest
     gmock
     pthread
     ${SOCI_LIBRARIES}
     ${SERVER_SYSTEM_LIBRARIES}
  )
  
  enable_testing()
  include(GoogleTest)
  gtest_discover_tests(rserver-tests)

endif()

