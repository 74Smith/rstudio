/*
 * JobLauncherVerification.cpp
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

#include <boost/algorithm/string.hpp>

#include <core/FileSerializer.hpp>
#include <core/gatekeeper/GateFeatures.hpp>
#include <core/r_util/RActiveSessions.hpp>
#include <core/system/Environment.hpp>
#include <core/system/PosixUser.hpp>
#include <core/system/Xdg.hpp>

#include <server/DBActiveSessionsStorage.hpp>
#include <server/ServerObject.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerProcessMonitor.hpp>
#include <server/gatekeeper/FeatureGating.hpp>
#include <server/jupyter/Jupyter.hpp>
#include <server/session/ServerSessionManager.hpp>
#include <server/session/ServerSessionProxy.hpp>
#include <server/vscode/VSCode.hpp>

#include <session/SessionConstants.hpp>
#include <session/SessionScopes.hpp>

#include "ServerJobLauncher.hpp"
#include "ServerJobLauncherParams.hpp"
#include "ServerJobLauncherRpc.hpp"
#include "ServerSessionLauncher.hpp"

namespace rstudio {
namespace server {
namespace session_proxy {
namespace overlay {

using namespace core;
using ExecutorWorkGuard =
    boost::asio::executor_work_guard<boost::asio::io_context::executor_type>;

namespace {

typedef boost::shared_ptr<rstudio::job_launcher::client::LauncherClient>
    LauncherClient;

LauncherClient s_launcherClient;
boost::asio::io_context s_ioContext;
boost::shared_ptr<boost::thread> s_serverThread;
core::system::User s_userInfo;

void serverThreadFunc()
{
   processMonitor().runProcesses();

   Error error = server()->run();
   if (error)
      LOG_ERROR(error);
}

void startServerThread()
{
   s_serverThread.reset(new boost::thread(serverThreadFunc));
}

void stopServerThread()
{
   server()->stop();
   server()->waitUntilStopped();
   processMonitor().terminateProcesses(boost::posix_time::seconds(5));
   s_serverThread->join();
}

boost::shared_ptr<ExecutorWorkGuard> createJobLauncherWork()
{
   return boost::make_shared<ExecutorWorkGuard>(s_ioContext.get_executor());
}

void doJobLauncherOperations(boost::shared_ptr<ExecutorWorkGuard>& pWork)
{
   // reset pointer to execution work guard
   //
   // it should still be captured by any asynchronous callbacks, but freeing it
   // here prevents the main thread from keeping a strong reference to it and
   // thus blocking forever
   pWork.reset();

   // run io_context until the work item is destroyed (callbacks are completed)
   s_ioContext.run();

   // io_context must be reset before being run again
   s_ioContext.restart();
}

Error checkClusterType(const std::string& clustersConfig,
                       const std::set<std::string>& allClusters,
                       const std::string& clusterType,
                       const std::string& clusterSetting,
                       std::set<std::string>* pOutClusters)
{
   if (clustersConfig.empty())
   {
      std::string supportedClusters =
          gatekeeper::isFeatureAllowed(core::gatekeeper::OffHostExecution,
                                       false)
              ? "all"
              : "local";
      std::cout << clusterSetting << " is empty - " << supportedClusters
                << " clusters may be used to launch " << clusterType << " jobs"
                << std::endl;
      *pOutClusters = allClusters;
   }
   else
   {
      std::vector<std::string> definedClusters;
      boost::algorithm::split(
          definedClusters, clustersConfig, boost::is_any_of(","));
      for (const std::string& definedCluster : definedClusters)
      {
         if (allClusters.count(definedCluster) == 0)
         {
            LOG_WARNING_MESSAGE(
                "Cluster defined in setting " + clusterSetting +
                " is not a configured Job Launcher cluster. Please ensure "
                "it is listed as a valid plugin within " +
                core::system::xdg::systemConfigFile("job-launcher.conf")
                    .getAbsolutePath());
         }
         else
         {
            if (!job_launcher::rpc::isLocalClusterType(clusterType))
            {
               Error error;
               if (!gatekeeper::isFeatureAllowed(
                       core::gatekeeper::OffHostExecution, &error))
               {
                  return error;
               }
            }
            std::cout << "Cluster " << definedCluster
                      << " is configured to support " << clusterType << " jobs"
                      << std::endl;
            pOutClusters->insert(definedCluster);
         }
      }
   }
   return Success();
}

Error ensureServerUserIsLauncherAdmin()
{
   std::cout << "Ensuring server-user is a Job Launcher admin..." << std::endl;
   auto workItem = createJobLauncherWork();

   Error error = Success();
   s_launcherClient->getUser(
       options().serverUser(),
       [workItem, &error](const json::Object& user) mutable
       {
          bool isAdmin;
          Error err = json::readObject(user, "isAdmin", isAdmin);
          if (err)
          {
             LOG_ERROR_MESSAGE(
                 "Unable to determine if server user is a Job Launcher admin - "
                 "could not read payload returned by Job Launcher: " +
                 user.write());
             error = err;
             return;
          }

          if (!isAdmin)
          {
             error = systemError(boost::system::errc::protocol_error,
                                 "server-user is not a Job Launcher admin - "
                                 "you must ensure that the rserver.conf "
                                 "server-user's group matches the "
                                 "Job Launcher admin-group parameter in order "
                                 "to correctly use the launcher",
                                 ERROR_LOCATION);
          }
       },
       [workItem, &error](const Error& err) mutable
       {
          error = err;
          LOG_ERROR_MESSAGE("Cannot connect to the Job Launcher service");
       });

   doJobLauncherOperations(workItem);
   return error;
}

Error fetchClusters(std::set<std::string>* pClusters,
                    std::set<std::string>* pContainerClusters)
{
   Error error = Success();

   std::cout << "Getting list of Job Launcher clusters..." << std::endl;
   auto workItem = createJobLauncherWork();

   s_launcherClient->getInfo(
       getServerStringOption(kVerifyInstallationUserOption),
       [workItem, &error, &pClusters, &pContainerClusters](
           const json::Object& info) mutable
       {
          json::Array clustersArray;
          json::readObject(info, "clusters", clustersArray);
          if (clustersArray.getSize() == 0)
          {
             error = systemError(
                 boost::system::errc::protocol_error,
                 "The Job Launcher service returned no clusters - "
                 "please ensure that you have clusters defined in the launcher "
                 "config "
                 "and that the Job Launcher plugins are running correctly",
                 ERROR_LOCATION);
             return;
          }

          for (const json::Value& val : clustersArray)
          {
             const json::Object& cluster = val.getObject();

             std::string name;
             std::string type;
             bool supportsContainers;
             Error err = json::readObject(cluster,
                                          "name",
                                          name,
                                          "type",
                                          type,
                                          "supportsContainers",
                                          supportsContainers);
             if (err)
             {
                error = err;
                return;
             }
             if (type != "Local" &&
                 !gatekeeper::isFeatureAllowed(
                     core::gatekeeper::OffHostExecution, &err))
             {
                error = err;
                return;
             }

             pClusters->insert(name);
             if (supportsContainers)
                pContainerClusters->insert(name);
          }
       },
       [workItem, &error](const Error& err) mutable
       {
          error = err;
          LOG_ERROR_MESSAGE("Cannot connect to the Job Launcher service");
       });

   doJobLauncherOperations(workItem);
   return error;
}

Error verifyClusterMounts(
    const std::set<std::string>& containerClusters,
    const std::vector<job_launcher::MountConfigEntry>& mounts,
    job_launcher::WorkbenchScope scope)
{
   bool containersRunAsRoot =
       getServerBoolOption(kLauncherSessionsContainerRunAsRoot);
   std::string homeMountPath = containersRunAsRoot ? "/root" : "/home";

   bool verifyProjectSharingMounts =
       getServerBoolOption(kServerProjectSharing) &&
       (scope == job_launcher::WorkbenchScope::ANY ||
        scope == job_launcher::WorkbenchScope::RSTUDIO);
   FilePath projectSharingRootDir(
       getServerStringOption(kServerProjectSharingRootDir));

   for (const std::string& cluster : containerClusters)
   {
      bool hasHomeMount = false;
      bool hasDataMount =
          true; // presume we don't need to check for a data dir mount

      // the following variables are used to validate that project sharing root
      // directories are mounted - their default value is true if they don't
      // need to be validated
      bool hasProjectSharingHomeMount =
          !verifyProjectSharingMounts || !projectSharingRootDir.isEmpty();
      bool hasProjectSharingMount =
          !verifyProjectSharingMounts || projectSharingRootDir.isEmpty();

      std::string dataMountPath = core::system::getenv("XDG_DATA_HOME");
      if (!dataMountPath.empty())
      {
         // we do need to check for a data dir mount if XDG_DATA_HOME is set
         hasDataMount = false;

         // clear vars from data directory since they won't be present in the
         // mount
         core::system::Options env;
         core::system::setenv(&env, "HOME", "");
         core::system::setenv(&env, "USER", "");
         dataMountPath = core::system::expandEnvVars(env, dataMountPath);
      }
      for (const auto& mount : mounts)
      {
         if ((mount.jobScope == job_launcher::JobTypeScope::ANY ||
              mount.jobScope == job_launcher::JobTypeScope::SESSION) &&
             (mount.workbenchScope == job_launcher::WorkbenchScope::ANY ||
              mount.workbenchScope == scope) &&
             (mount.cluster.empty() || mount.cluster == cluster))
         {
            if (mount.mount.mountPath.find(homeMountPath) != std::string::npos)
            {
               hasHomeMount = true;

               if (!hasProjectSharingHomeMount &&
                   !boost::algorithm::contains(mount.mount.mountPath, "{USER}"))
                  hasProjectSharingHomeMount = true;
            }

            if (mount.mount.mountPath.find(dataMountPath) != std::string::npos)
               hasDataMount = true;

            if (!hasProjectSharingMount &&
                projectSharingRootDir.isWithin(FilePath(mount.mount.mountPath)))
               hasProjectSharingMount = true;
         }
      }

      std::string workbenchStr;
      switch (scope)
      {
      case job_launcher::WorkbenchScope::ANY:
      case job_launcher::WorkbenchScope::RSTUDIO:
         workbenchStr = "RStudio";
         break;
      case job_launcher::WorkbenchScope::JUPYTER_LAB:
         workbenchStr = "JupyterLab";
         break;
      case job_launcher::WorkbenchScope::JUPYTER_NOTEBOOK:
         workbenchStr = "Jupyter Notebook";
         break;
      case job_launcher::WorkbenchScope::VS_CODE:
         workbenchStr = "VS Code";
         break;
      case job_launcher::WorkbenchScope::POSITRON:
         workbenchStr = "Positron";
         break;
      }

      if (!hasHomeMount)
      {
         return systemError(
             boost::system::errc::protocol_error,
             "No home directory mount configured for cluster " + cluster +
                 " and workbench " + workbenchStr +
                 " - you must configure a home directory mount in " +
                 core::system::xdg::systemConfigFile("launcher-mounts")
                     .getAbsolutePath() +
                 " for sessions to properly load user home directories",
             ERROR_LOCATION);
      }

      if (!hasDataMount)
      {
         return systemError(
             boost::system::errc::protocol_error,
             "No data directory mount configured for cluster " + cluster +
                 " and workbench " + workbenchStr +
                 " - you must configure a data directory mount in " +
                 core::system::xdg::systemConfigFile("launcher-mounts")
                     .getAbsolutePath() +
                 " for sessions to properly load user data from the "
                 " path " +
                 dataMountPath +
                 " configured in the XDG_DATA_HOME"
                 " environment variable",
             ERROR_LOCATION);
      }

      if (!hasProjectSharingHomeMount)
      {
         LOG_WARNING_MESSAGE(
             "The home directory mount for cluster " + cluster +
             " is a user-specific path, but a separate project sharing "
             "directory "
             "has not been configured. Users will not be able to access "
             "projects "
             "that have been shared with them unless all user home directories "
             "are "
             "mounted or a project sharing directory is set with the " +
             kServerProjectSharingRootDir + " option in " +
             core::system::xdg::systemConfigFile("rserver.conf")
                 .getAbsolutePath() +
             " and mounted");
      }

      if (!hasProjectSharingMount)
      {
         LOG_WARNING_MESSAGE(
             "The project sharing root directory " +
             projectSharingRootDir.getAbsolutePath() + " specified in " +
             core::system::xdg::systemConfigFile("rserver.conf")
                 .getAbsolutePath() +
             " is not configured to be mounted for cluster " + cluster +
             ". This directory must be mounted for users to access shared " +
             "projects from this cluster");
      }
   }

   return Success();
}

Error switchUser(const std::string& username)
{
   Error error = core::system::restorePriv();
   if (error)
      return error;

   // Don't chown the log dir here because we're just doing a verification of
   // launcher sessions, not running long-term
   return core::system::temporarilyDropPriv(username, false);
}

void activeSessions(boost::shared_ptr<r_util::ActiveSessions>* ppActiveSessions)
{
   FilePath scratchPath = core::system::xdg::userDataDir(
       s_userInfo.getUsername(), s_userInfo.getHomePath());

   std::shared_ptr<r_util::IActiveSessionsStorage> storage;
   if (options().sessionUseFileStorage())
      storage.reset(new r_util::FileActiveSessionsStorage(scratchPath, session::filePathToProjectId(scratchPath, FilePath(options().getOverlayOption(kSharedStoragePath)))));
   else
      storage.reset(new storage::DBActiveSessionsStorage(s_userInfo));

   *ppActiveSessions = boost::shared_ptr<r_util::ActiveSessions>(
       new r_util::ActiveSessions(storage, scratchPath));
}

Error createSession(r_util::SessionContext* pContext)
{
   // sesion must be created as the user so filesystem permissions are correct
   Error error = switchUser(s_userInfo.getUsername());
   if (error)
      return error;

   boost::shared_ptr<r_util::ActiveSessions> sessions;
   activeSessions(&sessions);

   std::string id;
   error = sessions->create(kProjectNone, "~", &id);
   if (error)
   {
      switchUser(options().serverUser());
      return error;
   }

   r_util::SessionScope scope = r_util::SessionScope::projectNone(id);
   *pContext = r_util::SessionContext(s_userInfo.getUsername(), scope);

   switchUser(options().serverUser());
   return Success();
}

Error createAdhocJobScript(FilePath* pPath)
{
   // script must be created as the user so filesystem permissions are correct
   Error error = switchUser(s_userInfo.getUsername());
   if (error)
      return error;

   error = FilePath::uniqueFilePath(s_userInfo.getHomePath().getAbsolutePath(),
                                    *pPath);
   if (error)
   {
      switchUser(options().serverUser());
      return error;
   }

   error = core::writeStringToFile(*pPath, "print(\"Hello world\")");
   switchUser(options().serverUser());

   return error;
}

Error destroySession(const r_util::SessionContext& context)
{
   // must switch users to properly destroy user's session
   Error error = switchUser(s_userInfo.getUsername());
   if (error)
      return error;

   boost::shared_ptr<r_util::ActiveSessions> sessions;
   activeSessions(&sessions);

   auto session = sessions->get(context.scope.id());
   if (session)
      error = session->destroy();

   switchUser(options().serverUser());
   return error;
}

Error deleteScript(const FilePath& script)
{
   // must switch users to properly destroy user's session
   Error error = switchUser(s_userInfo.getUsername());
   if (error)
      return error;

   error = script.remove();
   switchUser(options().serverUser());
   return error;
}

Error launchSession(const std::string& cluster,
                    const std::string& image,
                    const r_util::SessionContext& context,
                    rstudio::job_launcher::impls::JobPtr* ppJob)
{
   bool isRStudioOrWorkspaces = !context.scope.isJupyter() &&
                                !context.scope.isVSCode() &&
                                !context.scope.isPositron();

   Error error = Success();
   auto workItem = createJobLauncherWork();

   // for test jobs, we will not use any constraints or resource limits
   std::vector<rstudio::job_launcher::impls::PlacementConstraint> constraints;
   std::vector<rstudio::job_launcher::impls::ResourceLimit> limits;
   std::vector<std::string> queues;

   job_launcher::LaunchParameters launchParams(
       cluster, image, "Session Test Job", constraints, limits, queues, "");

   core::system::Options extraArgs;
   if (isRStudioOrWorkspaces)
      extraArgs.push_back(
          core::system::Option("--" kVerifyInstallationSessionOption, "1"));

   r_util::SessionLaunchProfile profile =
       createSessionLaunchProfile(context, extraArgs);
   std::vector<std::string> args =
       session_launcher::getJobLauncherArgs(launchParams);

   error = job_launcher::launchSession(
       profile,
       args,
       launchParams,
       std::string(),
       s_launcherClient,
       [workItem, cluster, &error, &ppJob](
           const http::Response& response) mutable
       {
          if (response.statusCode() != http::status::Ok)
          {
             error = systemError(
                 boost::system::errc::protocol_error,
                 "Invalid response when submitting job to launcher cluster " +
                     cluster + " - " + response.statusMessage() + " " +
                     response.body(),
                 ERROR_LOCATION);
             return;
          }

          json::Value responseVal;
          responseVal.parse(response.body());
          error = rstudio::job_launcher::impls::Job::fromJson(
              responseVal.getObject(), ppJob, false);
       },
       [workItem, &error](const Error& err) mutable { error = err; });

   if (error)
      return error;

   doJobLauncherOperations(workItem);

   std::string scopeStr;
   if (isRStudioOrWorkspaces)
      scopeStr = "R";
   else if (context.scope.isJupyter())
      scopeStr =
          context.scope.isJupyterLab() ? "JupyterLab" : "Jupyter Notebook";
   else if (context.scope.isVSCode())
      scopeStr = "VS Code";
   else if (context.scope.isPositron())
      scopeStr = "Positron";

   if (!error)
   {
      std::cout << "Launched " << scopeStr << " session job for cluster "
                << cluster;
      if (!image.empty())
         std::cout << " and image " << image;
      std::cout << std::endl;
   }
   else
   {
      std::cout << "Failed to launch " << scopeStr
                << " session job for cluster " << cluster;
      if (!image.empty())
         std::cout << " and image " << image;
      std::cout << std::endl;
   }

   return error;
}

Error launchAdhocJob(const std::string& cluster,
                     const std::string& image,
                     const FilePath& script,
                     rstudio::job_launcher::impls::JobPtr* ppJob)
{
   Error error = Success();
   auto workItem = createJobLauncherWork();

   const auto pJob = boost::make_shared<rstudio::job_launcher::impls::Job>();
   pJob->exe = "/bin/bash";
   pJob->user = s_userInfo.getUsername();
   pJob->name = "Adhoc Test Job";
   pJob->cluster = cluster;
   pJob->args = {"R",
                 "--slave",
                 "--no-save",
                 "--no-restore",
                 "-f",
                 script.getAbsolutePath()};

   if (!image.empty())
   {
      // create a simple adhoc job to ensure R is installed
      rstudio::job_launcher::impls::Container container;
      container.image = image;
      container.runAsGroupId = s_userInfo.getGroupId();
      container.runAsUserId = s_userInfo.getUserId();
      pJob->container = container;
   }

   error = job_launcher::submitJob(
       s_userInfo.getUsername(),
       pJob,
       true,
       s_launcherClient,
       [workItem, &ppJob](const rstudio::job_launcher::impls::JobPtr& pJob)
       { *ppJob = pJob; },
       [workItem, &error](const Error& err) { error = err; });

   if (error)
      return error;

   doJobLauncherOperations(workItem);

   if (!error)
   {
      std::cout << "Launched adhoc job for cluster " << cluster;
      if (!image.empty())
         std::cout << " and image " << image;
      std::cout << std::endl;
   }
   else
   {
      std::cout << "Failed to launch adhoc job for cluster " << cluster;
      if (!image.empty())
         std::cout << " and image " << image;
      std::cout << std::endl;
   }

   return error;
}

Error waitForJob(const rstudio::job_launcher::impls::JobPtr& pJob)
{
   Error error = Success();
   auto workItem = createJobLauncherWork();

   std::cout << "Waiting for job to run..." << std::endl;

   error = s_launcherClient->getJobStatus(
       pJob->id,
       pJob->user,
       [workItem, &error](const std::string& status,
                          const std::string& statusMessage)
       {
          if (status == rstudio::job_launcher::impls::Job::Status::Running)
          {
             std::cout << "Job is running" << std::endl
                       << "Waiting for job to finish..." << std::endl;
          }
          else if (status ==
                   rstudio::job_launcher::impls::Job::Status::Finished)
          {
             std::cout << "Job has finished running " << std::endl;
             return false;
          }
          else if (rstudio::job_launcher::impls::Job::Status::isTerminal(
                       status))
          {
             error = systemError(
                 boost::system::errc::protocol_error,
                 "Job transitioned to unexpected terminal state: " + status,
                 ERROR_LOCATION);
             return false;
          }
          else
          {
             std::cout << "Job transitioned to status " << status;
             if (!statusMessage.empty())
                std::cout << " with status message: " << statusMessage;
             std::cout << std::endl;
          }

          // keep streaming
          return true;
       },
       [workItem, &error](const Error& err) { error = err; });

   if (error)
      return error;

   doJobLauncherOperations(workItem);
   return error;
}

Error waitForExternalWorkbenchJob(
    const rstudio::job_launcher::impls::JobPtr& pJob)
{
   Error error = Success();
   auto workItem = createJobLauncherWork();

   std::cout << "Waiting for job to run..." << std::endl;

   error = s_launcherClient->getJobStatus(
       pJob->id,
       pJob->user,
       [workItem, &error](const std::string& status,
                          const std::string& statusMessage)
       {
          if (status == rstudio::job_launcher::impls::Job::Status::Running)
          {
             std::cout << "Job is running" << std::endl;
             return false;
          }
          else if (rstudio::job_launcher::impls::Job::Status::isTerminal(
                       status))
          {
             error = systemError(
                 boost::system::errc::protocol_error,
                 "Job transitioned to unexpected terminal state: " + status,
                 ERROR_LOCATION);
             return false;
          }
          else
          {
             std::cout << "Job transitioned to status " << status;
             if (!statusMessage.empty())
                std::cout << " with status message: " << statusMessage;
             std::cout << std::endl;
          }

          // keep streaming
          return true;
       },
       [workItem, &error](const Error& err) { error = err; });

   if (error)
      return error;

   doJobLauncherOperations(workItem);
   return error;
}

std::string exitCodeDiagnosticString(int ec, bool isSession)
{
   if (isSession)
   {
      switch (ec)
      {
      case 1:
         return "Ensure that the version of RSP and the session binary match";
      case 127:
         return "Ensure that the session binary and a version of R are both "
                "installed";
      case SESSION_EXIT_SCOPE_INVALID_SESSION:
      case SESSION_EXIT_SCOPE_INVALID_PROJECT:
      case SESSION_EXIT_SCOPE_MISSING_PROJECT:
         return "Ensure that the user's home directory is properly mounted";
      case SESSION_EXIT_INVALID_RPC_CONFIG:
         return "Ensure that the " kLauncherSessionsCallbackAddress
                " setting is properly configured";
      default:
         return std::string();
      }
   }
   else
   {
      switch (ec)
      {
      case 2:
         return "Ensure that the user's home directory is properly mounted";
      case 127:
         return "Ensure that a version of R is installed";
      default:
         return std::string();
      }
   }
}

Error verifyJobExitCode(const rstudio::job_launcher::impls::JobPtr& pJob,
                        bool isSession)
{
   Error error = Success();
   auto workItem = createJobLauncherWork();

   boost::optional<int> exitCode;
   error = s_launcherClient->getJobState(
       pJob->id,
       {"exitCode"},
       pJob->user,
       [workItem, &error, &exitCode](
           const rstudio::job_launcher::impls::JobPtr& pJob)
       { exitCode = pJob->exitCode; },
       [workItem, &error](const Error& err) { error = err; });

   if (error)
      return error;

   doJobLauncherOperations(workItem);

   if (error)
      return error;

   if (exitCode == boost::none)
   {
      return systemError(boost::system::errc::protocol_error,
                         "No exit code returned for job",
                         ERROR_LOCATION);
   }

   int ec = exitCode.get();
   if (ec != 0)
   {
      return systemError(boost::system::errc::protocol_error,
                         "Job exited with code " +
                             safe_convert::numberToString(ec) + " - " +
                             exitCodeDiagnosticString(ec, isSession),
                         ERROR_LOCATION);
   }
   else
   {
      std::cout << "Job exited successfully" << std::endl;
   }

   return Success();
}

std::string getJobOutput(const rstudio::job_launcher::impls::JobPtr& pJob)
{
   auto workItem = createJobLauncherWork();

   std::cout << "Fetching job output..." << std::endl;

   std::string jobOutput, jobErr;
   s_launcherClient->getJobOutput(
       pJob->id,
       pJob->user,
       [workItem, &jobOutput, &jobErr](const json::Object& outputObj)
       {
          if (outputObj.isEmpty())
             return false;

          std::string outputType, output;
          Error error = json::readObject(
              outputObj, "outputType", outputType, "output", output);
          if (error)
          {
             LOG_ERROR_MESSAGE("Could not parse job output stream object: " +
                               outputObj.write());
             LOG_ERROR(error);
             return false;
          }

          if (outputType == "stdout" || outputType == "mixed")
          {
             jobOutput += output;
          }
          else
          {
             jobErr += output;
          }

          // keep streaming
          return true;
       },
       [workItem](const Error& error) { LOG_ERROR(error); });

   doJobLauncherOperations(workItem);

   std::string allOutput = jobOutput;
   if (!jobErr.empty())
      allOutput += "\n" + jobErr;

   return allOutput;
}

Error hasJobOutput(const rstudio::job_launcher::impls::JobPtr& pJob,
                   const std::string& strMatch,
                   std::string* pOutput)
{
   auto workItem = createJobLauncherWork();

   std::cout << "Fetching job output..." << std::endl;

   Error error;
   std::string jobOutput, jobErr;
   s_launcherClient->getJobOutput(
       pJob->id,
       pJob->user,
       [workItem, pOutput, strMatch, &error, &jobOutput, &jobErr](
           const json::Object& outputObj)
       {
          if (outputObj.isEmpty())
          {
             error = systemError(boost::system::errc::protocol_error,
                                 "Session failed to run",
                                 ERROR_LOCATION);
             *pOutput = jobErr.empty() ? jobOutput : jobErr;
             return false;
          }

          std::string outputType, output;
          error = json::readObject(
              outputObj, "outputType", outputType, "output", output);
          if (error)
          {
             error = systemError(boost::system::errc::protocol_error,
                                 "Could not parse job output stream object: " +
                                     outputObj.write(),
                                 ERROR_LOCATION);
             return false;
          }

          if (outputType == "stdout" || outputType == "mixed")
          {
             jobOutput += output;
          }
          else
          {
             jobErr += output;
          }

          if (jobOutput.find(strMatch) != std::string::npos ||
              jobErr.find(strMatch) != std::string::npos)
          {
             // job output matches - stop streaming
             return false;
          }

          // keep streaming
          return true;
       },
       [workItem, &error](const Error& err) { error = err; });

   doJobLauncherOperations(workItem);

   return error;
}

void killExternalWorkbenchJob(const rstudio::job_launcher::impls::JobPtr& pJob)
{
   auto workItem = createJobLauncherWork();

   s_launcherClient->commandJob(
       pJob->id,
       pJob->user,
       rstudio::job_launcher::client::JobOperationKill,
       [workItem]() {},
       [workItem](const Error& error) { LOG_ERROR(error); });

   doJobLauncherOperations(workItem);
}

Error verifySession(const std::string& cluster, const std::string& image)
{
   rstudio::job_launcher::impls::JobPtr pJob;
   r_util::SessionContext context;

   Error error = createSession(&context);
   if (error)
      return error;

   error = launchSession(cluster, image, context, &pJob);
   if (error)
   {
      destroySession(context);
      return error;
   }

   error = waitForJob(pJob);
   if (error)
   {
      destroySession(context);
      return error;
   }

   error = verifyJobExitCode(pJob, true);
   if (error)
   {
      // Print this part first in case getJobOutput hangs
      std::cout << "Error starting job: " + error.asString() << std::endl;
      std::cout << "Job output: " << std::endl;

      std::string jobOutput = getJobOutput(pJob);
      std::cout << "---------------------------------------------------"
                << std::endl
                << jobOutput << std::endl
                << "---------------------------------------------------"
                << std::endl;
   }

   Error err = destroySession(context);
   if (err)
      LOG_ERROR(err);

   return error;
}

Error verifyJupyterSession(const std::string& cluster,
                           const std::string& image,
                           job_launcher::WorkbenchScope workbenchScope)
{
   std::string sessionId = r_util::generateScopeId();

   r_util::SessionScope scope;
   if (workbenchScope == job_launcher::WorkbenchScope::JUPYTER_LAB)
      scope = r_util::SessionScope::jupyterLabSession(sessionId);
   else
      scope = r_util::SessionScope::jupyterNotebookSession(sessionId);

   rstudio::job_launcher::impls::JobPtr pJob;
   r_util::SessionContext context(s_userInfo.getUsername(), scope);

   Error error = launchSession(cluster, image, context, &pJob);
   if (error)
      return error;

   error = waitForExternalWorkbenchJob(pJob);
   if (error)
   {
      // simply log error here instead of returning because we want to get the
      // job output
      LOG_ERROR(error);
   }

   std::string errMsg;
   error = hasJobOutput(pJob, "is running", &errMsg);
   if (error)
   {
      if (errMsg.find("not found"))
      {
         std::cout << "Jupyter failed to run. Command not found:" << std::endl
                   << "---------------------------------------------------"
                   << std::endl
                   << errMsg << std::endl;

         // Log warning, but don't fail the verification
         std::string errMsg =
             "Jupyter sessions are enabled, but no valid Jupyter installation was found. \
\nTo install Jupyter please follow the instructions in the Administration Guide: https://docs.posit.co/ide/server-pro/integration/jupyter-standalone.html.\
\nOr you can disable Jupyter sessions in jupyter.conf.";
         LOG_WARNING_MESSAGE(errMsg);

         // Return here since there's no job to terminate
         return Success();
      }
      else
      {
         std::cout << "Jupyter session failed to run. Job output: " << std::endl
                   << "---------------------------------------------------"
                   << std::endl
                   << errMsg << std::endl;
         return error;
      }
   }
   else
      std::cout << "Jupyter session is running successfully" << std::endl;

   killExternalWorkbenchJob(pJob);
   return Success();
}

Error verifyVSCodeSession(const std::string& cluster,
                          const std::string& image,
                          job_launcher::WorkbenchScope workbenchScope)
{
   std::string sessionId = r_util::generateScopeId();

   r_util::SessionScope scope = r_util::SessionScope::vscodeSession(sessionId);

   rstudio::job_launcher::impls::JobPtr pJob;
   r_util::SessionContext context(s_userInfo.getUsername(), scope);

   Error error = launchSession(cluster, image, context, &pJob);
   if (error)
      return error;

   error = waitForExternalWorkbenchJob(pJob);
   if (error)
   {
      // simply log error here instead of returning because we want to get the
      // job output
      LOG_ERROR(error);
   }

   std::string errMsg;
   error = hasJobOutput(pJob, "listening", &errMsg);
   if (error)
   {
      std::cout << "VS Code session failed to run. Job output: " << std::endl
                << "---------------------------------------------------"
                << std::endl
                << errMsg << std::endl;
      return error;
   }
   else
      std::cout << "VS Code session is running successfully" << std::endl;

   killExternalWorkbenchJob(pJob);
   return Success();
}

Error verifyAdhocJob(const std::string& cluster, const std::string& image)
{
   rstudio::job_launcher::impls::JobPtr pJob;

   FilePath script;
   Error error = createAdhocJobScript(&script);
   if (error)
      return error;

   error = launchAdhocJob(cluster, image, script, &pJob);
   if (error)
   {
      deleteScript(script);
      return error;
   }

   error = waitForJob(pJob);
   if (error)
   {
      deleteScript(script);
      return error;
   }

   error = verifyJobExitCode(pJob, false);
   if (error)
   {
      std::string jobOutput = getJobOutput(pJob);
      std::cout << "Job output: " << std::endl
                << "---------------------------------------------------"
                << std::endl
                << jobOutput << std::endl
                << "---------------------------------------------------"
                << std::endl;
   }

   Error err = deleteScript(script);
   if (err)
      LOG_ERROR(err);

   return error;
}

Error verifySessionJobs(const std::set<std::string>& sessionClusters,
                        const std::set<std::string>& containerClusters)
{
   // start the RSP server in a separate thread
   // we have to run the RSP server so that sessions can test connectivity
   // back to the server (for RPCs, inclduing Job Launcher streaming)
   startServerThread();

   for (const std::string& cluster : sessionClusters)
   {
      // determine if we should start a container for this job
      bool useContainer = (containerClusters.count(cluster) > 0);

      if (useContainer)
      {
         // determine which images we should launch test jobs for
         std::set<std::string> imagesToLaunch;
         std::string defaultImage =
             getServerStringOption(kLauncherSessionsContainerImage);
         if (!defaultImage.empty())
            imagesToLaunch.insert(defaultImage);

         std::set<std::string> sessionImages =
             job_launcher::getConfiguredSessionContainerImages();
         for (const std::string& sessionImage : sessionImages)
            imagesToLaunch.insert(sessionImage);

         if (imagesToLaunch.size() == 0)
         {
            std::cout
                << "Cluster " << cluster
                << " does not have any session images explicitly configured"
                   " in  " +
                       core::system::xdg::systemConfigFile("rserver.conf")
                           .getAbsolutePath() +
                       " or " kLauncherSessionsContainerImage
                       " config settings. Skipping launch of test"
                       " job since we do not know which images we can use"
                << std::endl;
            continue;
         }

         // verify sessions for each configured session image
         for (const std::string& image : imagesToLaunch)
         {
            Error error = verifySession(cluster, image);
            if (error)
            {
               stopServerThread();
               return error;
            }
         }
      }
      else
      {
         // verify non-container session
         Error error = verifySession(cluster, std::string());
         if (error)
         {
            stopServerThread();
            return error;
         }
      }
   }

   stopServerThread();

   return Success();
}

Error verifyJupyterSessionJobs(const std::set<std::string>& sessionClusters,
                               const std::set<std::string>& containerClusters,
                               job_launcher::WorkbenchScope scope)
{
   for (const std::string& cluster : sessionClusters)
   {
      // determine if we should start a container for this job
      bool useContainer = (containerClusters.count(cluster) > 0);

      if (useContainer)
      {
         // determine which images we should launch test jobs for
         std::set<std::string> imagesToLaunch;
         std::string defaultImage =
             jupyter::options().defaultSessionContainerImage();
         if (!defaultImage.empty())
            imagesToLaunch.insert(defaultImage);

         std::set<std::string> sessionImages =
             jupyter::sessionContainerImages();
         for (const std::string& sessionImage : sessionImages)
            imagesToLaunch.insert(sessionImage);

         if (imagesToLaunch.size() == 0)
         {
            std::cout << "Cluster " << cluster
                      << " does not have any Jupyter session images explicitly "
                         "configured"
                         " in " +
                             core::system::xdg::systemConfigFile("jupyter.conf")
                                 .getAbsolutePath() +
                             "  - Skipping launch of test"
                             " job since we do not know which images we can use"
                      << std::endl;
            continue;
         }

         // verify sessions for each configured session image
         for (const std::string& image : imagesToLaunch)
         {
            Error error = verifyJupyterSession(cluster, image, scope);
            if (error)
               return error;
         }
      }
      else
      {
         // verify non-container session
         Error error = verifyJupyterSession(cluster, std::string(), scope);
         if (error)
            return error;
      }
   }

   return Success();
}

Error verifyVSCodeSessionJobs(const std::set<std::string>& sessionClusters,
                              const std::set<std::string>& containerClusters,
                              job_launcher::WorkbenchScope scope)
{
   for (const std::string& cluster : sessionClusters)
   {
      // determine if we should start a container for this job
      bool useContainer = (containerClusters.count(cluster) > 0);

      if (useContainer)
      {
         // determine which images we should launch test jobs for
         std::set<std::string> imagesToLaunch;
         std::string defaultImage =
             vscode::options().defaultSessionContainerImage();
         if (!defaultImage.empty())
            imagesToLaunch.insert(defaultImage);

         std::set<std::string> sessionImages = vscode::sessionContainerImages();
         for (const std::string& sessionImage : sessionImages)
            imagesToLaunch.insert(sessionImage);

         if (imagesToLaunch.size() == 0)
         {
            std::cout << "Cluster " << cluster
                      << " does not have any VS Code session images explicitly "
                         "configured"
                         " in " +
                             core::system::xdg::systemConfigFile("vscode.conf")
                                 .getAbsolutePath() +
                             " - Skipping launch of test"
                             " job since we do not know which images we can use"
                      << std::endl;
            continue;
         }

         // verify sessions for each configured session image
         for (const std::string& image : imagesToLaunch)
         {
            Error error = verifyVSCodeSession(cluster, image, scope);
            if (error)
               return error;
         }
      }
      else
      {
         // verify non-container session
         Error error = verifyVSCodeSession(cluster, std::string(), scope);
         if (error)
            return error;
      }
   }

   return Success();
}

Error verifyAdhocJobs(const std::set<std::string>& adhocClusters,
                      const std::set<std::string>& containerClusters)
{
   for (const std::string& cluster : adhocClusters)
   {
      // determine if we should start a container for this job
      bool useContainer = (containerClusters.count(cluster) > 0);

      if (useContainer)
      {
         // determine which images we should launch test jobs for
         std::set<std::string> images =
             job_launcher::getConfiguredAdhocJobContainerImages();
         if (images.size() == 0)
         {
            std::cout
                << "Cluster " << cluster
                << " does not have any adhoc jobs images"
                   " explicitly configured in " +
                       core::system::xdg::systemConfigFile("rserver.conf")
                           .getAbsolutePath() +
                       " " kLauncherAdhocJobsContainerImages " config setting."
                       " Skipping launch of test job since we do not know which"
                       " images we can use"
                << std::endl;
            continue;
         }

         // verify adhoc jobs for each configured image
         for (const std::string& image : images)
         {
            Error error = verifyAdhocJob(cluster, image);
            if (error)
               return error;
         }
      }
      else
      {
         // verify non-container adhoc job
         Error error = verifyAdhocJob(cluster, std::string());
         if (error)
            return error;
      }
   }

   return Success();
}

} // anonymous namespace

Error initialize()
{
   // create a new launcher client to service async requests
   s_launcherClient = job_launcher::createLauncherClient(s_ioContext);

   // cache user information for the job launcher user
   std::string username = getServerStringOption(kVerifyInstallationUserOption);
   Error error =
       core::system::User::getUserFromIdentifier(username, s_userInfo);
   if (error)
      return error;

   return Success();
}

Error verifyJobLauncher(const std::string& test)
{
   Error error = initialize();
   if (error)
      return error;

   error = ensureServerUserIsLauncherAdmin();
   if (error)
      return error;

   std::set<std::string> clusters;
   std::set<std::string> containerClusters;
   error = fetchClusters(&clusters, &containerClusters);
   if (error)
      return error;

   std::string clustersStr = boost::join(clusters, ", ");
   std::cout << "Job launcher configured with the following clusters: "
             << clustersStr << std::endl;

   // match clusters to defined adhoc and session clusters (if set)
   std::set<std::string> adhocClusters, sessionClusters;
   std::string adhocClustersConf =
       getServerStringOption(kLauncherAdhocJobsClusters);
   std::string sessionClustersConf =
       getServerStringOption(kLauncherSessionsClusters);

   error = checkClusterType(adhocClustersConf,
                            clusters,
                            "adhoc",
                            kLauncherAdhocJobsClusters,
                            &adhocClusters);
   if (error)
      return error;

   error = checkClusterType(sessionClustersConf,
                            clusters,
                            "session",
                            kLauncherSessionsClusters,
                            &sessionClusters);
   if (error)
      return error;

   bool launcherSessionsEnabled = getServerBoolOption(kLauncherSessionsEnabled);
   if (launcherSessionsEnabled && sessionClusters.size() == 0)
   {
      // launcher sessions enabled but no available clusters to start on
      return systemError(boost::system::errc::invalid_argument,
                         kLauncherSessionsEnabled
                         " is enabled but there are no clusters "
                         "available to launch sessions on",
                         ERROR_LOCATION);
   }

   // if launcher sessions are enabled and we have container
   // clusters then make sure we have a home mount specified
   if (launcherSessionsEnabled && !containerClusters.empty())
   {
      std::vector<job_launcher::MountConfigEntry> mounts =
          job_launcher::getConfiguredMounts();
      if (mounts.empty())
      {
         return systemError(
             boost::system::errc::protocol_error,
             "At least one cluster is configured to launch session jobs"
             " but no mounts are configured in " +
                 core::system::xdg::systemConfigFile("launcher-mounts")
                     .getAbsolutePath() +
                 ". A home directory mount must be configured at minimum",
             ERROR_LOCATION);
      }

      // ensure we have a home directory mount for each session cluster
      std::set<std::string> sessionContainerClusters;
      std::set_intersection(sessionClusters.begin(),
                            sessionClusters.end(),
                            containerClusters.begin(),
                            containerClusters.end(),
                            std::inserter(sessionContainerClusters,
                                          sessionContainerClusters.begin()));
      error = verifyClusterMounts(sessionContainerClusters,
                                  mounts,
                                  job_launcher::WorkbenchScope::RSTUDIO);
      if (error)
         return error;
   }

   if (launcherSessionsEnabled && (test.empty() || test == "r-sessions"))
   {
      // verify that we can start session jobs on each applicable cluster
      error = verifySessionJobs(sessionClusters, containerClusters);
      if (error)
         return error;
   }

   // attempt to launch an adhoc job to each defined cluster
   if (!adhocClusters.empty() && (test.empty() || test == "adhoc-jobs"))
   {
      error = verifyAdhocJobs(adhocClusters, containerClusters);
      if (error)
         return error;
   }

   // check Jupyter configuration
   bool labsEnabled = jupyter::options().labsEnabled();
   bool notebooksEnabled = jupyter::options().notebooksEnabled();

   if ((labsEnabled || notebooksEnabled) &&
       (test.empty() || test == "jupyter-sessions"))
   {
      std::vector<std::string> jupyterVec = jupyter::sessionClusters();
      std::set<std::string> jupyterClusters;
      if (jupyterVec.empty())
      {
         // all clusters can be used to launch Jupyter jobs
         jupyterClusters = clusters;
      }
      else
      {
         std::copy(jupyterVec.begin(),
                   jupyterVec.end(),
                   std::inserter(jupyterClusters, jupyterClusters.begin()));
      }

      if (jupyterClusters.empty())
      {
         return systemError(boost::system::errc::protocol_error,
                            "Jupyter sessions are enabled, but no clusters are "
                            "defined to run them",
                            ERROR_LOCATION);
      }

      if (!containerClusters.empty())
      {
         // ensure we have a home mount for Jupyter sessions
         std::vector<job_launcher::MountConfigEntry> mounts =
             job_launcher::getConfiguredMounts();
         if (mounts.empty())
         {
            return systemError(
                boost::system::errc::protocol_error,
                "At least one cluster is configured to launch Jupyter session "
                "jobs"
                " but no mounts are configured in " +
                    core::system::xdg::systemConfigFile("launcher-mounts")
                        .getAbsolutePath() +
                    ". A home directory mount must be configured",
                ERROR_LOCATION);
         }

         std::set<std::string> jupyterContainerClusters;
         std::set_intersection(jupyterClusters.begin(),
                               jupyterClusters.end(),
                               containerClusters.begin(),
                               containerClusters.end(),
                               std::inserter(jupyterContainerClusters,
                                             jupyterContainerClusters.begin()));

         if (labsEnabled)
         {
            error =
                verifyClusterMounts(jupyterContainerClusters,
                                    mounts,
                                    job_launcher::WorkbenchScope::JUPYTER_LAB);
            if (error)
               return error;
         }

         if (notebooksEnabled)
         {
            error = verifyClusterMounts(
                jupyterContainerClusters,
                mounts,
                job_launcher::WorkbenchScope::JUPYTER_NOTEBOOK);
            if (error)
               return error;
         }
      }

      // attempt to launch Jupyter sessions
      if (labsEnabled)
      {
         error = verifyJupyterSessionJobs(
             jupyterClusters,
             containerClusters,
             job_launcher::WorkbenchScope::JUPYTER_LAB);
         if (error)
            return error;
      }

      if (notebooksEnabled)
      {
         error = verifyJupyterSessionJobs(
             jupyterClusters,
             containerClusters,
             job_launcher::WorkbenchScope::JUPYTER_NOTEBOOK);
         if (error)
            return error;
      }
   }

   // check VS Code configuration
   bool vscodeEnabled = vscode::options().enabled();
   if (vscodeEnabled && (test.empty() || test == "vscode-sessions"))
   {
      std::vector<std::string> vscodeVec = vscode::sessionClusters();
      std::set<std::string> vscodeClusters;
      if (vscodeVec.empty())
      {
         // all clusters can be used to launch VS Code sessions
         vscodeClusters = clusters;
      }
      else
      {
         std::copy(vscodeVec.begin(),
                   vscodeVec.end(),
                   std::inserter(vscodeClusters, vscodeClusters.begin()));
      }

      if (vscodeClusters.empty())
      {
         return systemError(boost::system::errc::protocol_error,
                            "VS Code sessions are enabled, but no clusters are "
                            "defined to run them",
                            ERROR_LOCATION);
      }

      if (!containerClusters.empty())
      {
         // ensure we have a home mount for VS Code sessions
         std::vector<job_launcher::MountConfigEntry> mounts =
             job_launcher::getConfiguredMounts();
         if (mounts.empty())
         {
            return systemError(
                boost::system::errc::protocol_error,
                "At least one cluster is configured to launch VS Code session "
                "jobs"
                " but no mounts are configured in " +
                    core::system::xdg::systemConfigFile("launcher-mounts")
                        .getAbsolutePath() +
                    ". A home directory mount must be configured",
                ERROR_LOCATION);
         }

         std::set<std::string> vscodeContainerClusters;
         std::set_intersection(vscodeClusters.begin(),
                               vscodeClusters.end(),
                               containerClusters.begin(),
                               containerClusters.end(),
                               std::inserter(vscodeContainerClusters,
                                             vscodeContainerClusters.begin()));

         error = verifyClusterMounts(vscodeContainerClusters,
                                     mounts,
                                     job_launcher::WorkbenchScope::VS_CODE);
         if (error)
            return error;
      }

      // attempt to launch VS Code sessions
      error = verifyVSCodeSessionJobs(vscodeClusters,
                                      containerClusters,
                                      job_launcher::WorkbenchScope::VS_CODE);
      if (error)
         return error;
   }

   std::cout << "No errors" << std::endl;
   return Success();
}

} // namespace overlay
} // namespace session_proxy
} // namespace server
} // namespace rstudio
