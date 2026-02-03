/*
 * LauncherMain.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */


#include <iostream>
#include <stdio.h>

#include <boost/algorithm/string.hpp>
#include <boost/make_shared.hpp>

#include <core/Log.hpp>
#include <core/ProgramStatus.hpp>
#include <core/SocketRpc.hpp>
#include <core/DistributedEvents.hpp>

#include <core/system/Process.hpp>
#include <core/system/System.hpp>
#include <core/system/PosixChildProcessTracker.hpp>
#include <core/system/PosixGroup.hpp>
#include <core/system/encryption/Encryption.hpp>

#include <core/r_util/REnvironment.hpp>
#include <core/r_util/RVersionsPosix.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/system/encryption/EncryptionConfiguration.hpp>
#include <shared_core/system/SyslogDestination.hpp>

#include <server_core/RVersionsScanner.hpp>
#include <server_core/system/PAMSession.hpp>
#include <server_core/system/User.hpp>
#include <server_core/sessions/SessionEvents.hpp>

#include <monitor/MonitorClient.hpp>

#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionProcessConfigFilter.hpp>

#include "LauncherServer.hpp"
#include "LauncherOptions.hpp"
#include "LauncherSessionSetup.hpp"

#include "launcher-config.h"

#include <sys/prctl.h>

#define EX_FORCE 101 // also defined in RSession.hpp
#define EX_CONTINUE 100

using namespace rstudio;
using namespace rstudio::core;
using namespace rstudio::launcher;
using namespace boost::placeholders;
using rstudio::core::system::PAMSession;

namespace {

boost::shared_ptr<launcher::Server> s_pLauncherServer;

const char * const kProgramIdentity = "rserver-launcher";

void setDeathSig()
{
   // sets the death sig to ensure this process executes after our parent (rserver)
   // exits - we have to do this after every privilege change because changing the uid
   // causes this flag to be reset - without this, any erroneous exits of rserver will
   // cause rserver-launcher executables to pile up, since they will become orphans
   int res = ::prctl(PR_SET_PDEATHSIG, SIGTERM);
   if (res == -1)
      LOG_ERROR(systemError(errno, ERROR_LOCATION));
}

// utility to execute a priviliged operation
void executePrivileged(boost::function<void()> func)
{
   using namespace rstudio::core::system;

   // only assume privilege if we are not in stdin mode
   // stdin mode (used for the Job Launcher), runs this process as the session user
   // and is not privileged
   if (!options().stdinMode())
   {
      Error error = restorePriv();
      if (error)
         LOG_ERROR(error);
   }

   func();

   if (!options().stdinMode())
   {
      Error error = temporarilyDropPriv(rstudio::launcher::options().serverUser(), true);
      if (error)
         LOG_ERROR(error);

      setDeathSig();
   }
}


void saveServerRpcAuthCookie(const std::string& sessionRuntimeDir, const std::string& refreshToken)
{
   const FilePath sessionRuntimeDirPath = FilePath(sessionRuntimeDir);
   const FilePath refreshTokenFile = sessionRuntimeDirPath.completePath("refresh");

   Error error = refreshTokenFile.ensureFile(true);
   if (error)
      system::safeLogToSyslog(kProgramIdentity, log::LogLevel::ERR, error.asString());

   error = sessionRuntimeDirPath.changeFileMode(FileMode::USER_READ_WRITE_EXECUTE);
   if (error)
      system::safeLogToSyslog(kProgramIdentity, log::LogLevel::ERR, error.asString());

   error = refreshTokenFile.changeFileMode(FileMode::USER_READ_WRITE);
   if (error)
      system::safeLogToSyslog(kProgramIdentity, log::LogLevel::ERR, error.asString());

   error = core::writeStringToFile(refreshTokenFile, refreshToken);
   if (error)
      system::safeLogToSyslog(kProgramIdentity, log::LogLevel::ERR, error.asString());
}

bool getEnvVarFromOptions(const core::system::Options& environment, const std::string& varName, std::string* pResult)
{
   core::system::Options::const_iterator it = std::find_if(environment.begin(), environment.end(),
                                                     [varName](const core::system::Option& value)
                                                     {
                                                        return value.first == varName;
                                                     });

   if (it == environment.end())
      return false;

   *pResult = it->second;
   return true;
}

bool initServerRpcAuthCookie(r_util::SessionLaunchProfile& profile)
{
   std::string rpcCookie, refreshToken;

   // obtain the RPC cookie from the profile itself
   // this cookie authenticates and identifies the user
   if (!getEnvVarFromOptions(profile.config.environment, kRstudioRpcCookieEnvVar, &rpcCookie))
   {
      LOG_ERROR_MESSAGE("Could not find the auth cookie for user " + profile.context.username +
                        " session " + profile.context.scope.id());
      return false;
   }
   // Set this in the environment to be used for the new process
   core::system::setenv(&profile.config.environment, kRstudioRpcCookieEnvVar, rpcCookie);

   // Also set this in the processes environment so we can use it in invokeServerRpc
   core::system::setenv(kRstudioRpcCookieEnvVar, rpcCookie);

   if (!getEnvVarFromOptions(profile.config.environment, kRstudioRefreshTokenEnvVar, &refreshToken))
   {
      LOG_DEBUG_MESSAGE("No refresh token for " + profile.context.username +
                        " session " + profile.context.scope.id());

   }
   else
   {
      // Set the token in the runtime dir if we have a token
      const FilePath sessionRuntimeDir =
            options().runtimeDir().completePath(profile.context.scope.sessionId());
      system::setenv(
            &profile.config.environment, "PWB_SESSION_RUNTIME_DIR", sessionRuntimeDir.getAbsolutePath());
      LOG_DEBUG_MESSAGE("Using refresh token for " + profile.context.username + " session " + profile.context.scope.id());
   }

   return true;
}

void eventRequestSuccess(const core::json::Value& res)
{
   LOG_DEBUG_MESSAGE("Received success response from distributed event request");
}

void eventRequestError(const core::Error &inError)
{
   Error error = inError;
   error.addProperty("description", "Error notifying rserver of session status change");
   LOG_ERROR(error);
}

Error invokeServerRpc(const json::JsonRpcRequest& request, json::Value* pResult)
{
   std::string serverAddress = options().serverAddress();

   LOG_DEBUG_MESSAGE("Invoking Server RPC " + request.method + " on " + serverAddress);

   // Currently used only in launcher mode
   BOOST_ASSERT(!serverAddress.empty());

   http::URL url(serverAddress);
   Error error = Success();
   if (!url.isValid())
   {
      // not a valid url - we assume this is just a hostname or IP address
      std::string tcpPort = options().serverPort();
      error = socket_rpc::invokeRpc(
            serverAddress,
            tcpPort,
            false, // no SSL
            false, // no cert verification
            boost::posix_time::seconds(options().connectionTimeout()),
            request.method,
            request.toJsonObject(),
            pResult);
   }
   else
   {
      // valid url - combine url path with requested endpoint
      bool verifySslCerts = options().verifySslCerts();
      error = socket_rpc::invokeRpc(
            url.hostname(),
            url.portStr(),
            url.protocol() == "https",
            verifySslCerts,
            boost::posix_time::seconds(options().connectionTimeout()),
            url.path() + request.method,
            request.toJsonObject(),
            pResult);
   }
   return error;
}

Error invokeServerRpc(const std::string& endpoint, const json::Value& param0, json::Value* pResult)
{
   core::json::JsonRpcRequest request;
   request.method = endpoint;
   request.params.push_back(param0);

   return invokeServerRpc(request, pResult);
}

std::map<std::string, boost::posix_time::ptime> s_startTimeCache;

void onSessionExit(int exitCode,
                   PidType pid,
                   boost::shared_ptr<r_util::SessionLaunchProfile> &pProfile,
                   boost::shared_ptr<PAMSession> pPAM)
{
   if (pProfile)
      LOG_DEBUG_MESSAGE("Process exit: " + pProfile->executablePath + " for: " + pProfile->context.username + " with status: " + std::to_string(exitCode));
   else
      LOG_DEBUG_MESSAGE("Process exit without launch profile");

   // close the session if dictated by our options or if the session exited
   // due to SIGUSR2 (the signal we use for force-suspend)
   if ((options().pamSessionsClose() || (exitCode == EX_FORCE)) && pPAM)
   {
      LOG_DEBUG_MESSAGE("Closing pam session");
      boost::function<void()> closePAM = boost::bind(&PAMSession::close, pPAM);
      executePrivileged(closePAM);
      LOG_DEBUG_MESSAGE("Done closing pam session");
   }

   if (!s_pLauncherServer)
      return;

   using namespace server_core::sessions;
   core::DistributedEvent distEvent(core::DistEvtSessionStatusChanged,
                                    SessionStatusEvent(pProfile->context.username,
                                                       pProfile->context.scope.id(),
                                                       SessionStatusEvent::Status::Finished,
                                                       pid, exitCode).toJson());

   distributed_events::emitDistributedEventAsync(
      s_pLauncherServer->ioContext(),
      kDistEvtTargetWorkspacesEvent,
      pProfile->context.username,
      distEvent,
      eventRequestSuccess,
      eventRequestError);

   // Don't consider sessions that are "restarting" to have ended just yet.
   // Unfortunately, this means that if we are load-balanced and the new process
   // for the session ends up on a different node, we won't be able to track its
   // total duration because we don't have its original start time.
   auto it = s_startTimeCache.find(pProfile->context.scope.id());
   if (exitCode == EX_CONTINUE || it == s_startTimeCache.end())
   {
      return;
   }

   const boost::posix_time::ptime started = it->second;
   s_startTimeCache.erase(it);
   const boost::posix_time::ptime finished =
      boost::posix_time::microsec_clock::universal_time();

   std::string state = r_util::kActivityStateFinished;
   if (exitCode == EX_FORCE)
   {
      state = r_util::kActivityStateSuspended;
   }
   else if (exitCode != 0)
   {
      state = r_util::kActivityStateFailed;
   }

   distributed_events::emitDistributedEventAsync(
      s_pLauncherServer->ioContext(),
      kDistEvtTargetServer,
      kDistEvtTargetSession,
      core::DistributedEvent(
         DistEvtSessionExit,
         SessionExit(pProfile->context.username, kWorkbenchRStudio, state,
                     started, finished).toJson(),
         "workspaces"),
      eventRequestSuccess,
      eventRequestError);
}

std::vector<core::r_util::RVersion> readRVersions(bool logErrors = true)
{
   static std::vector<r_util::RVersion> versions;
   static std::time_t lastWriteTime = 0;

   FilePath versionsPath = options().rVersionsPath();
   if (!versionsPath.isEmpty())
   {
      std::time_t writeTime = versionsPath.getLastWriteTime();

      // only re-read the file contents if they have changed
      // we allow re-reads for older timestamps in case a previous version
      // of the file is restored, such as if rolled back to a known good state
      if (lastWriteTime != 0 && writeTime == lastWriteTime)
         return versions;

      // clear out versions before reading into them again
      // to overwrite instead of append
      versions.clear();

      Error error = r_util::validatedReadRVersionsFromFile(versionsPath,
                                                           &versions);
      if (error && logErrors)
         LOG_ERROR(error);

      lastWriteTime = writeTime;
   }

   return versions;
}

std::vector<core::r_util::RVersion> readRVersions(r_util::SessionLaunchProfile& profile)
{
   // job launcher sessions - scan the node for R versions if the server-specified versions
   // do not exist (such as if we are running in a container)
   std::vector<r_util::RVersion> versions = readRVersions(false);

   if (!versions.empty())
      return versions;

   // scan the system for R versions and use those instead of
   // serving from the cache file
   LOG_INFO_MESSAGE("Scanning container for R versions...");

   // Respect the modules-bin-path server setting when scanning versions or fall
   // back to the .bashrc default. We need to use a non-empty value here
   // otherwise any R versions with an associated module will be skipped.
   //
   // Of course it's nuts to use environment modules in a container, but some
   // HPC environments may wish to mix modules and Singularity containers.
   std::string modulesBinPath = "~/.bashrc";
   for (const auto& env : profile.config.environment)
   {
      if (env.first != "RSTUDIO_R_MODULE_SCRIPT")
         continue;

      if (FilePath(env.second).exists())
      {
         LOG_DEBUG_MESSAGE("Using module initialization script: " + env.second);
         modulesBinPath = env.second;
      }
      else
      {
         // We want to issue a warning here because this is *probably* caused by
         // a Singularity misconfiguration like failing to mount the script into
         // the container.
         LOG_WARNING_MESSAGE("Module initialization script " + env.second +
                             " is missing, falling back to ~/.bashrc");
      }

      break;
   }

   RVersionsScanner scanner(true, "", "", "", r_util::RVersion(), {},
                            modulesBinPath);
   versions = scanner.getRVersions();

   LOG_INFO_MESSAGE("Found " +
                    safe_convert::numberToString(versions.size()) +
                    " R versions");

   for (const r_util::RVersion& version : versions)
   {
      LOG_INFO_MESSAGE("R version: " + version.number() + " - " + version.homeDir().getAbsolutePath());
   }

   // set up environment for found system version - this ensures that
   // if no specific R version is set for a session, the default will be properly
   // loaded. normally this environment comes from the ServerLauncher, but in containerized
   // sessions the server has no idea what versions of R are available to use
   r_util::RVersion sysVersion;
   std::string errMessage;
   bool success = scanner.detectSystemRVersion(&sysVersion, &errMessage);
   if (success)
   {
      LOG_INFO_MESSAGE("Setting R environment for R version: " + sysVersion.number());
      for (const auto& var : sysVersion.environment())
      {
         LOG_INFO_MESSAGE(var.first + "=" + var.second);
      }

      r_util::setREnvironmentVars(sysVersion.environment(), &profile.config.environment);
   }
   else
   {
      LOG_ERROR_MESSAGE("Failed to set system R version: " + errMessage);
   }

   // convert the R versions to JSON representation to pass to rsession
   json::Array versionsJson = r_util::versionsToJson(versions);
   core::system::setenv(&profile.config.environment, kRStudioRVersionsJson, versionsJson.write());

   return versions;
}

void setupRpcAuthCookie(const std::string &runtimeDir, const std::string& refreshToken,
                        const system::User& user, system::ProcessConfig* pProcessConfig)
{
   if (!refreshToken.empty())
      saveServerRpcAuthCookie(runtimeDir, refreshToken);
}

Error setupSession(r_util::SessionLaunchProfile& profile,
                  const std::vector<core::r_util::RVersion>& rVersions,
                  boost::shared_ptr<PAMSession>& pPAM,
                  core::system::ProcessConfigFilter* pProcessConfigFilter)
{
   std::string runtimeDir, refreshToken;

   bool hasToken = true;
   if (!getEnvVarFromOptions(profile.config.environment, "PWB_SESSION_RUNTIME_DIR", &runtimeDir))
      hasToken = false;
   if (!getEnvVarFromOptions(profile.config.environment, kRstudioRefreshTokenEnvVar, &refreshToken))
      hasToken = false;
   else // Remove this from the environment - the session will read it from the file
      core::system::unsetenv(&profile.config.environment, kRstudioRefreshTokenEnvVar);

   core::FilePath sharedStoragePath = FilePath(options().sharedStoragePath());

   if (!profile.context.scope.isJupyter() && 
       !profile.context.scope.isVSCode() &&
       !profile.context.scope.isPositron())
   {
      // add process config filter if we aren't in development mode
      *pProcessConfigFilter = session::processConfigFilter(
         [hasToken, runtimeDir, refreshToken, sharedStoragePath](const system::User& user, const core::FilePath& userScratchPath)
         {
            if (hasToken)
               saveServerRpcAuthCookie(runtimeDir, refreshToken);

            if (options().sessionUseFileStorage())
               return std::shared_ptr<core::r_util::IActiveSessionsStorage>(new r_util::FileActiveSessionsStorage(userScratchPath, session::filePathToProjectId(userScratchPath, sharedStoragePath)));
            else
               return std::shared_ptr<core::r_util::IActiveSessionsStorage>(new core::r_util::RpcActiveSessionsStorage(
                  user,
                  userScratchPath,
                  [](const json::JsonRpcRequest& request, json::JsonRpcResponse* pResponse)
                  {
                     json::Value result;
                     Error error = invokeServerRpc(request, &result);
                     if (error)
                        return error;
                     
                     bool success = json::JsonRpcResponse::parse(result, pResponse);
                     if (!success)
                     {
                        error = Error(json::errc::ParseError, ERROR_LOCATION);
                        error.addProperty(
                           "description",
                           "Unable to parse the response for RPC request: " + request.toJsonObject().write());
                        error.addProperty("response", result.write());
                     }

                     return error;
                  }));
         },
         rVersions,
         options().projectSharingEnabled(),
         options().sharedStoragePath());
   }
   else if ((profile.context.scope.isVSCode() || profile.context.scope.isPositron()) && hasToken)
   {
      *pProcessConfigFilter = boost::bind(setupRpcAuthCookie, runtimeDir, refreshToken, _1, _2);
   }

   // determine execution path for jupyter or vscode sessions
   if (profile.context.scope.isJupyter())
   {
      setEditorExecutablePath(kJupyterPathEnvVar, kJupyterExecEnvVar, kJupyterExecutableName, "", &profile.config.environment);
   }
   if (profile.context.scope.isVSCode())
   {
      std::string defaultPath = kVSCodePathDefault;
      setEditorExecutablePath(kVSCodePathEnvVar, kVSCodeExecEnvVar, kVSCodeExecutableName, defaultPath, &profile.config.environment);
   }
   if (profile.context.scope.isPositron())
   {
      setEditorExecutablePath(kPositronPathEnvVar, kPositronExecEnvVar, kPositronExecutableName, kPositronPathDefault, &profile.config.environment);
   }

   // Before going through the login process, let's double-check that the user really does exist on the system
   // this helps prevent a bad condition where the user no longer exists after forking
   // but before exec, which can cause rserver-launcher to hang indefinitely
   core::system::User user;
   Error error = core::system::User::getUserFromIdentifier(profile.context.username, user);
   if (error)
   {
      error.addProperty("description", "Failed to get user from identifier: " + profile.context.username);
      LOG_ERROR(error);
      return error;
   }

   // For server mode, this is the request handler thread of the parent process. 
   // Need to call PAMSession login in the child process, i.e. with pamAfterFork = true.
   bool pamAfterFork = !options().stdinMode();
   if (options().pamSessionsEnabled())
   {
      // initiate a PAM session -- create as shared_ptr so that we
      // can bind it into the child process exit handler
      pPAM.reset(new PAMSession(options().pamProfile(),
                                false,
                                options().pamSessionsClose(),
                                options().pamSessionsRequirePasswordPrompt()));

      // login (assume priv first)
      // if this is a launcher session and there is no password, we do not attempt
      // to login as it would certainly fail (no password and no root privilege for rootok)
      if (!(options().stdinMode() && profile.password.empty()))
      {
         if (!pamAfterFork)
         {
            LOG_DEBUG_MESSAGE("PAM login start for: " + profile.context.username);

            executePrivileged(boost::bind(&PAMSession::login, pPAM,
                                          profile.context.username, profile.password));
            if (pPAM->status() != PAM_SUCCESS)
               return Error("PAM", pPAM->status(), pPAM->lastError(), ERROR_LOCATION);

            LOG_DEBUG_MESSAGE("PAM login success for: " + profile.context.username);

            // append PAM environment to config
            for (core::system::Options::const_iterator
                   it = pPAM->environment().begin();
                   it != pPAM->environment().end();
                   ++it)
            {
               core::system::setenv(&profile.config.environment, it->first, it->second);
            }
         }
         else
         {
            profile.config.pamSessionFilter = [=](core::system::ProcessConfig& config) -> core::Error {
               // Note: this is running after-fork, before exec so logging won't work
               int pamStatus = pPAM->login(profile.context.username, profile.password);
               if (pamStatus != PAM_SUCCESS)
               {
                  return Error("PAM login", pamStatus, pPAM->lastError(), ERROR_LOCATION);
               }

               if (pPAM->status() != PAM_SUCCESS)
                  return Error("PAM", pPAM->status(), pPAM->lastError(), ERROR_LOCATION);

               for (core::system::Options::const_iterator
                      it = pPAM->environment().begin();
                      it != pPAM->environment().end();
                      ++it)
               {
                  core::system::setenv(&config.environment, it->first, it->second);
               }
               return Success();
            };
            if (!profile.password.empty())
               LOG_DEBUG_MESSAGE("PAM running after fork for: " + profile.context.username + " with a password");
            else
               LOG_DEBUG_MESSAGE("PAM running after fork for: " + profile.context.username + " with no password");
         }
      }
      else
      {
         LOG_DEBUG_MESSAGE("PAM sessions are enabled, but the Launcher session has no password to sign in with. "
                           "Skipping PAM session initialization.");
      }
   }

   return Success();
}

Error launchSession(boost::shared_ptr<r_util::SessionLaunchProfile>& pProfile,
                   rstudio::core::system::ChildProcessTracker* pChildTracker)
{
   boost::shared_ptr<PAMSession> pPAM;
   core::system::ProcessConfigFilter processConfigFilter;

   std::vector<core::r_util::RVersion> rVersions = readRVersions();
   Error error = setupSession(*pProfile, rVersions, pPAM, &processConfigFilter);
   if (error)
   {
      error.addProperty("description", "Failed to setup session child process: " + pProfile->executablePath);
      LOG_ERROR(error);
      return error;
   }

   // (in case it overrides the launch context username)
   std::string user = pPAM && !pPAM->user().empty() ? pPAM->user() : pProfile->context.username;

   std::string pamDetail = options().pamSessionsEnabled() ? "pam enabled" : "pam disabled";
   LOG_DEBUG_MESSAGE("Launching: " + pProfile->executablePath + " for user: " + user + " " + pamDetail);

   // launch session as a child process
   PidType pid = -1;
   error = core::system::launchChildProcess(pProfile->executablePath,
                                            user,
                                            pProfile->config,
                                            processConfigFilter,
                                            &pid);
   if (error)
   {
      error.addProperty("description", "Failed to launch session child process: " + pProfile->executablePath);
      LOG_ERROR(error);
      return error;
   }

   using namespace server_core::sessions;

   core::DistributedEvent distEvent(core::DistEvtSessionStatusChanged,
                                    SessionStatusEvent(pProfile->context.username,
                                                       pProfile->context.scope.id(),
                                                       SessionStatusEvent::Status::Starting,
                                                       pid, -1).toJson());
   distributed_events::emitDistributedEventAsync(s_pLauncherServer->ioContext(), kDistEvtTargetWorkspacesEvent,
                                                  pProfile->context.username, distEvent, eventRequestSuccess, eventRequestError);

   // Track when the session began if we haven't already.
   if (s_startTimeCache.find(pProfile->context.scope.id()) == s_startTimeCache.end())
   {
      s_startTimeCache[pProfile->context.scope.id()] =
         boost::posix_time::microsec_clock::universal_time();
   }

   // track process and hookup onSessionExit handler
   pChildTracker->addProcess(pid, boost::bind(onSessionExit, _2, pid, pProfile, pPAM));

   return Success();
}

Error launchJobLauncherSession(r_util::SessionLaunchProfile& profile,
                               const std::vector<r_util::RVersion>& rVersions)
{
   bool isRStudioOrWorkspaces = !profile.context.scope.isJupyter() &&
      !profile.context.scope.isVSCode() &&
      !profile.context.scope.isPositron();
   
   // default runAsUser - run as whoever we were launched as
   std::string runAsUser;

   // first, create the container user if specified
   if (options().createContainerUser())
   {
      bool createUser = true;

      uint32_t uid = safe_convert::stringTo(options().containerUserUid(), 0);
      if (uid == 0)
      {
         return Error(boost::system::errc::invalid_argument,
                      "Invalid container UID " + options().containerUserUid(),
                      ERROR_LOCATION);
      }

      uint32_t gid = safe_convert::stringTo(options().containerUserGid(), 0);
      if (gid == 0)
      {
         return Error(boost::system::errc::invalid_argument,
                      "Invalid container GID " + options().containerUserGid(),
                      ERROR_LOCATION);
      }

      std::vector<std::string> groupNames;
      std::vector<uint32_t> groupIds;
      const std::string containerUserGroups = options().containerUserGroups();
      if (!containerUserGroups.empty())
      {
         std::vector<std::string> groupNameIds;
         boost::algorithm::split(groupNameIds, containerUserGroups, boost::is_any_of(","));
         for (const std::string &groupNameId : groupNameIds)
         {
            size_t eqIx = groupNameId.find('=');
            if (eqIx == std::string::npos || groupNameId.length() - eqIx <= 1)
            {
               LOG_ERROR_MESSAGE("Could not parse containerUserGroups option - expected name1=123,name2=234: " + containerUserGroups);
               break;
            }
            std::string groupName = groupNameId.substr(0, eqIx);
            std::string groupIdStr = groupNameId.substr(eqIx+1);
            uint32_t groupId = safe_convert::stringTo(groupIdStr, 0);
            if (groupId == 0)
            {
               if (groupIdStr == "0")
               {
                  LOG_ERROR_MESSAGE("Skipping invalid zero groupId for group " + groupName);
                  continue;
               }
               else
               {
                  LOG_ERROR_MESSAGE("Could not parse containerUserGroups group id: " + options().containerUserGroups() + " for id: " + groupIdStr);
                  break;
               }
            }
            groupNames.push_back(groupName);
            groupIds.push_back(groupId);
         }
      }

      if (createUser)
      {
         LOG_INFO_MESSAGE("Creating container user: " + profile.context.username + ":" + std::to_string(uid) + " with primary group: " +
                           std::to_string(gid) + " and " + std::to_string(groupNames.size()) + " supplemental groups");

         Error error = server_core::system::user::createUser(profile.context.username,
                                                             uid,
                                                             gid,
                                                             options().containerUserHomeDir(),
                                                             options().containerUserShell(),
                                                             profile.password);
         if (!error)
         {
            // run as the created user - when creating container users, we should have initially
            // started out as root, and we want to lower privilege
            runAsUser = profile.context.username;

            int numGroups = groupNames.size();
            if (numGroups > 0)
            {
               for (int i = 0; i < numGroups; i++)
               {
                  uint32_t groupId = groupIds[i];
                  std::string groupName = groupNames[i];


                  bool needsCreate = true;
                  bool addToUser = true;

                  core::system::group::Group group;

                  // Does this group id already exist? If it's a match for the name, skip the create, otherwise don't add it to the user
                  error = core::system::group::groupFromId(groupId, &group);
                  if (!error)
                  {
                     if (group.name != groupName)
                     {
                        LOG_DEBUG_MESSAGE("Container user init: group with id: " + std::to_string(groupId) + " exists with: " + group.name +
                                          " not the requested name: " + groupName);
                        // We're going to add this group to the user anyway because it's hard to ensure group names match due to the differing rules
                        // between LDAP/AD and unix
                     }
                     needsCreate = false;
                  }
                  // Now check if the group name exists
                  if (needsCreate && addToUser)
                  {
                     error = core::system::group::groupFromName(groupName, &group);
                     if (!error)
                     {
                        if (group.groupId != groupId)
                        {
                           LOG_WARNING_MESSAGE("Container user init: group with name already exists: " + group.name + ":" +
                                               std::to_string(group.groupId) + " skipping group id: " + std::to_string(groupId));
                           addToUser = false;
                        }
                        needsCreate = false;
                     }

                     if (needsCreate && addToUser)
                     {
                        error = server_core::system::user::createGroup(groupName, groupId);
                        if (error)
                        {
                           // Possibly the name is not valid - as a fallback, try creating the group with another name so we at least
                           // get the permissions for this user for this group id.
                           std::string canonGroupName = "rstudio-group-" + std::to_string(groupId);
                           Error canonError = server_core::system::user::createGroup(canonGroupName, groupId);
                           if (canonError)
                           {
                              addToUser = false;
                              LOG_ERROR(error); // Logging original error
                           }
                           else
                              LOG_DEBUG_MESSAGE("Replacing invalid group name: " + groupName + " with: " + canonGroupName + " for id: " + std::to_string(groupId));
                        }
                        else
                           LOG_DEBUG_MESSAGE("Created: " + groupName + ":" + std::to_string(groupId));
                     }
                  }

                  if (addToUser)
                  {
                     error = server_core::system::user::addUserToGroup(runAsUser, groupId);
                     if (error)
                        LOG_ERROR(error);
                     else
                        LOG_DEBUG_MESSAGE("Added: " + groupName + " to user: " + runAsUser);
                  }

               }
            }
         }
         else
            return error;
      }
   }

   if (isRStudioOrWorkspaces)
   {
      // if we have a profile version of R (from /etc/rstudio/profiles),
      // try to match it and set its environment variables so that the session launches
      // with the correct version of R (if no overrides were specified)
      std::string profileRVersion = core::system::getenv(profile.config.environment, kLauncherProfileRVersion);
      if (!profileRVersion.empty())
      {
         LOG_INFO_MESSAGE("Restoring profile R version: " + profileRVersion);

         // search for a matching R version
         r_util::RVersion profileVersion;
         for (const r_util::RVersion& version : rVersions)
         {
            if (boost::starts_with(version.homeDir().getAbsolutePath(), profileRVersion))
            {
               profileVersion = version;
               break;
            }
         }

         // set the version's environment variables to "load" the version
         for (const core::system::Option& envVar : profileVersion.environment())
         {
            core::system::setenv(&profile.config.environment, envVar.first, envVar.second);
         }

         if (profileVersion.empty())
         {
            LOG_WARNING_MESSAGE("Could not find R version at " + profileRVersion);
         }
         else
            LOG_INFO_MESSAGE("Profile R version " + profileVersion.number() + " restored");
      }
   }

   // initialize the session (PAM + R Versions)
   boost::shared_ptr<PAMSession> pPAM;
   core::system::ProcessConfigFilter processConfigFilter;
   Error error = setupSession(profile, rVersions, pPAM, &processConfigFilter);
   if (error)
   {
      // if PAM initialization fails, continue anyway (we consider it best effort for the Job Launcher)
      LOG_ERROR(error);
   }

   if (isRStudioOrWorkspaces)  
   {
      // launch rsession in standalone mode and tell it to bind on all interfaces with the specified port
      // this ensures that out-of-proc rserver instances can connect to it via TCP/IP
      profile.config.args.push_back(std::make_pair("--" kVerifySignaturesSessionOption, "1"));
      profile.config.args.push_back(std::make_pair("--" kStandaloneSessionOption, "1"));
      profile.config.args.push_back(std::make_pair("--" kLauncherSessionOption, "1"));
      profile.config.args.push_back(std::make_pair("--" kWwwAddressSessionOption, "0.0.0.0"));

      if (options().logStderr())
      {
         profile.config.args.push_back({"--log-stderr", "1"});
      }
   }

   if (options().forwardEnvironment())
   {
      // add desired overridden environment on top of the existing environment
      // doing it this way ensures that the session env vars overwrite the existing environment
      // instead of the other way around
      core::system::Options modifiedEnv;
      core::system::getModifiedEnv(profile.config.environment, &modifiedEnv);
      profile.config.environment = modifiedEnv;

      // remove user environment variables here to ensure that they are set properly
      // if and when we change users when running the session executable
      core::system::unsetenv(&profile.config.environment, "USER");
      core::system::unsetenv(&profile.config.environment, "HOME");
      core::system::unsetenv(&profile.config.environment, "LOGNAME");
   }

   // Set up any requested AWS environment variables. We must do this *after*
   // we've forwarded the parent environment to ensure we don't e.g. inherit an
   // AWS environment injected by a Kubernetes service account.
   //
   // Note that we don't attempt to validate that the user in question has
   // access to these roles, because (a) we know that will be enforced by AWS;
   // and (b) a user could trivially circumvent this protection anyway by
   // overriding the environment variables on their IDE process later on.
   if (!options().awsRoleArn().empty() && !options().runtimeDir().isEmpty())
   {
      setAwsEnvironment(options().awsRoleArn(), options().awsRoleSessionName(),
                        options().runtimeDir(), &profile.config.environment);
   }

   // Set up any requested Databricks environment variables.
   if (!options().databricksInstance().empty())
   {
      
      // only pass the host (no schema) to the session 
      // url should already be validated out of config
      const std::string databricksInstanceUrl = options().databricksInstance();
      system::setenv(&profile.config.environment, "DATABRICKS_HOST",
                     http::URL(databricksInstanceUrl).host());

      // Use a session-scoped subdirectory to prevent Databricks credentials
      // from different sessions from clobbering one another.
      const FilePath databricksCfg = options().runtimeDir()
        .completePath(profile.context.scope.sessionId())
        .completePath("databricks.cfg");
      system::setenv(&profile.config.environment, "DATABRICKS_CONFIG_FILE",
                     databricksCfg.getAbsolutePath());
      system::setenv(&profile.config.environment, "DATABRICKS_CONFIG_PROFILE",
                     "workbench");
   }

   // Set up any requested Snowflake environment variables.
   if (!options().snowflakeAccount().empty())
   {
      system::setenv(&profile.config.environment, "SNOWFLAKE_ACCOUNT",
                     options().snowflakeAccount());

      // This is a nonstandard environment variable, but we need some way to
      // indicate what role existing Snowflake tokens are for, otherwise we
      // can't request the correct scopes.
      system::setenv(&profile.config.environment, "SNOWFLAKE_ROLE",
                     options().snowflakeRole());

      // Use a session-scoped subdirectory to prevent Snowflake credentials
      // from different sessions from clobbering one another.
      const FilePath home = options().runtimeDir()
        .completePath(profile.context.scope.sessionId());
      system::setenv(&profile.config.environment, "SNOWFLAKE_HOME",
                     home.getAbsolutePath());
   }

   // replace this executable with the session itself
   // there is no point in keeping this process around as the parent of the session
   // since the role of this Launcher process in the Job Spawning pipeline is simply
   // to properly setup the session environment

   error = core::system::runProcess(profile.executablePath, runAsUser, profile.config, processConfigFilter);

   // runProcess only returns if there is an error
   return error;
}

} // anonymous namespace

int main(int argc, char * const argv[]) 
{
   try
   {
      // initialize log
      core::log::setProgramId(kProgramIdentity);
      system::initializeLog(kProgramIdentity, core::log::LogLevel::WARN);

      // ignore SIGPIPE
      Error error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // restrict core dumps (shared secret in memory)
      error = core::system::restrictCoreDumps();
      if (error)
         LOG_ERROR(error);

      // read options
      Options& options = launcher::options();
      ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode();

      core::system::crypto::encryption::initialize();

      // enable stderr logging if requested
      if(options.logStderr())
         system::initializeStderrLog(kProgramIdentity, core::log::LogLevel::WARN);

      if (!options.stdinMode())
      {
         // default mode - this rserver-launcher process runs as a service that launches rworkspaces and rsessions if not using the job launcher

         if (core::system::realUserIsRoot())
         {
            if (options.pamSessionsEnabled())
               LOG_DEBUG_MESSAGE("Starting launcher server with privileges and pam enabled");
            else
               LOG_DEBUG_MESSAGE("Starting launcher server with privileges and pam disabled");

            // if we have privilege, drop it
            error = core::system::temporarilyDropPriv(options.serverUser(), true);
            if (error)
               return core::system::exitFailure(error, ERROR_LOCATION);
         }
         else if (options.pamSessionsEnabled())
         {
            // if we don't have privilege, ensure we're not trying to use PAM sessions; we need
            // privilege to start and end them
            LOG_ERROR_MESSAGE("Must run rserver-launcher as root when PAM sessions are enabled");
            return EXIT_FAILURE;
         }
         else
            LOG_DEBUG_MESSAGE("Starting launcher server without privileges and pam disabled");

         setDeathSig();

         // create a child process tracker
         using namespace core::system;
         ChildProcessTracker childTracker;

         // setup event service
         s_pLauncherServer.reset(new launcher::Server(
             boost::bind(launchSession, _1, &childTracker),
             boost::bind(&ChildProcessTracker::notifySIGCHILD, &childTracker)));

         Error error = socket_rpc::initialize();
         if (error)
            LOG_ERROR(error);
         
         // register async log handler
         monitor::initializeMonitorClient(core::system::getenv(kMonitorSocketPathEnvVar),
                                          options.monitorSharedSecret(),
                                          s_pLauncherServer->ioContext());
         core::log::addLogDestination(
            monitor::client().createLogDestination(core::system::generateShortenedUuid(), core::log::LogLevel::WARN, kProgramIdentity));

         // run single threaded HTTP server
         error = s_pLauncherServer->run();
         s_pLauncherServer.reset();
         if (error)
         {
            LOG_DEBUG_MESSAGE("Exiting rserver-launcher process due to error: " + error.asString());
            return core::system::exitFailure(error, ERROR_LOCATION);
         }
      }
      else
      {
         // stdin mode - used when spawning sessions through the Job Launcher
         // this current Launcher executable has been launched on some node in a cluster by the Job Launcher
         // spawn the rsession process from information obtained via stdin

         // read profile json from stdin
         std::string input = string_utils::consumeStdin(string_utils::StdinMultiLine);

         // parse input to json object
         json::Value inputJsonValue;
         if (inputJsonValue.parse(input))
         {
            LOG_ERROR_MESSAGE("Unable to parse input: " + input);
            return EXIT_FAILURE;
         }

         if (!inputJsonValue.isObject())
         {
            LOG_ERROR_MESSAGE("Input json was not a json object: " + input);
            return EXIT_FAILURE;
         }

         // convert json to launch profile
         const json::Object& inputJson = inputJsonValue.getObject();
         r_util::SessionLaunchProfile profile = r_util::sessionLaunchProfileFromJson(inputJson);

         if (!initServerRpcAuthCookie(profile))
         {
            LOG_ERROR_MESSAGE("Failed to initialize RPC Auth Cookie");
            return EXIT_FAILURE;
         }

         // set the auth cookie in the environment for this user's invokeServerRpc request
         if (!profile.encryptionKey.empty())
         {
            [&profile, &options]() mutable
            {
               LOG_DEBUG_MESSAGE("Requesting encrypted credentials for session user " + profile.context.username + " session " + profile.context.scope.id());


               json::Value result;
               Error error = invokeServerRpc("/job_launcher_rpc/get_session_password",
                                             json::Value(profile.context.scope.id()), &result);
               if (error)
               {
                  error.addProperty("description", "Server rpc to retrieve session password failed");
                  return;
               }

               if (!result.isObject())
               {
                  LOG_ERROR_MESSAGE("Server rpc response did not contain an object with the encrypted password for user " + profile.context.username + " session " + profile.context.scope.id());
                  return;
               }

               json::Object object = result.getObject();
               if (!object.hasMember("password"))
               {
                  LOG_ERROR_MESSAGE("Server response did not contain the encrypted password for user " + profile.context.username + " session " + profile.context.scope.id());
                  return;
               }
               std::string encryptedPassword = object["password"].getString();
               LOG_DEBUG_MESSAGE("Got encrypted password for user " + profile.context.username + " session " + profile.context.scope.id());

               error = r_util::decryptProfilePassword(profile, encryptedPassword);
               if (error)
               {
                  LOG_ERROR_MESSAGE("Session with an encrypted password but failed to decrypt for user " + profile.context.username + " session " + profile.context.scope.id());
                  return;
               }
               LOG_DEBUG_MESSAGE("Decrypted password for user " + profile.context.username + " session " + profile.context.scope.id());
            } ();
         }
         else
            LOG_DEBUG_MESSAGE("No encryption key in profile to fetch password");

         // read R versions only if we are launching an R session
         std::vector<r_util::RVersion> rVersions;
         if (!profile.context.scope.isJupyter() && !profile.context.scope.isVSCode() && !profile.context.scope.isPositron())
            rVersions = readRVersions(profile);

         error = launchJobLauncherSession(profile, rVersions);
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }

      LOG_DEBUG_MESSAGE("Exiting rserver-launcher with success");
      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION

   LOG_DEBUG_MESSAGE("Exiting rserver-launcher with failure status");
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE;
}

