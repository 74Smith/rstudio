/*
 * Jupyter.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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

#include <server/jupyter/Jupyter.hpp>

#include <core/RegexUtils.hpp>
#include <core/system/PosixChildProcess.hpp>

#include <shared_core/SafeConvert.hpp>

#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerSecureUriHandler.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/ServerUriHandlers.hpp>

#include <server_core/http/HeaderConstants.hpp>

#include <session/SessionConstants.hpp>

#include "../ServerJobLauncher.hpp"

#include <boost/algorithm/string.hpp>

#include <shared_core/Error.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace jupyter {

namespace {

core::system::Options s_labOptions;
core::system::Options s_notebookOptions;

std::vector<std::string> s_sessionClusters;
std::vector<std::string> s_adhocClusters;

std::set<std::string> s_sessionContainerImages;
std::set<std::string> s_adhocJobContainerImages;

const std::string DEFAULT_LAB_VERSION_STR("3.0.0");

core::system::Options parseOptionsFromString(const std::string& optionsStr)
{
   core::system::Options options;

   // split options by spaces
   std::vector<std::string> args;
   boost::split(args, optionsStr, boost::is_any_of(" "));

   for (const std::string& arg : args)
   {
      options.emplace_back(arg, std::string());
   }

   return options;
}

void parseLabOptions()
{
   std::string args = jupyter::options().labCommand() + " " + jupyter::options().labArgs();
   s_labOptions = parseOptionsFromString(args);
}

void parseNotebookOptions()
{
   std::string args = jupyter::options().notebookCommand() + " " + jupyter::options().notebookArgs();
   s_notebookOptions = parseOptionsFromString(args);
}

void parseSessionClusters()
{
   std::string clustersStr = jupyter::options().sessionClusters();
   if (!clustersStr.empty())
      boost::algorithm::split(s_sessionClusters, clustersStr, boost::is_any_of(","));
}

void parseAdhocClusters()
{
   std::string clustersStr = jupyter::options().adhocClusters();
   if (!clustersStr.empty())
      boost::algorithm::split(s_adhocClusters, clustersStr, boost::is_any_of(","));
}

void parseSessionsContainerImages()
{
   std::string imagesStr = jupyter::options().sessionContainerImages();
   if (!imagesStr.empty())
      boost::algorithm::split(s_sessionContainerImages, imagesStr, boost::is_any_of(","));
}

void parseAdhocJobsContainerImages()
{
   std::string imagesStr = jupyter::options().adhocContainerImages();
   if (!imagesStr.empty())
      boost::algorithm::split(s_adhocJobContainerImages, imagesStr, boost::is_any_of(","));
}

void handleInvalidAuth(boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   // set the URL back to the original incoming URL before it was transformed for routing
   // this will ensure that if the user needs to sign in due to invalid auth, they are routed
   // to the correct place
   std::string originalUri = ptrConnection->request().headerValue(kSessionOriginalUri);
   const_cast<http::Request&>(ptrConnection->request()).setUri(originalUri);

   // make sure the redirect is not transformed
   ptrConnection->response().setHeader(kRStudioNoTransformRedirect, "1");

   // redirect to sign in
   auth::handler::refreshCredentialsThenContinue(ptrConnection);
}

} // anonymous namespace

std::string LabVersion::toStr() const
{
   return safe_convert::numberToString(majorVersion) + "." +
          safe_convert::numberToString(minorVersion) + "." +
          safe_convert::numberToString(patchVersion);
}

void LabVersion::parseVersion(const std::string& versionStr)
{
   boost::smatch match;
   boost::regex versionRegex("^([\\d])+(.[\\d]+)?(.[\\d]+)?$");
   if (regex_utils::search(versionStr.begin(), versionStr.end(), match, versionRegex))
   {
      if (match.size() == 1)
      {
         majorVersion = safe_convert::stringTo(match[1], 0);
         minorVersion = 0;
         patchVersion = 0;
      }
      else if (match.size() == 2)
      {
         majorVersion = safe_convert::stringTo(match[1], 0);
         minorVersion = safe_convert::stringTo(match[2], 0);
         patchVersion = 0;
      }
      else
      {
         majorVersion = safe_convert::stringTo(match[1], 0);
         minorVersion = safe_convert::stringTo(match[2], 0);
         patchVersion = safe_convert::stringTo(match[3], 0);
      }
   }
   else
   {
      LOG_ERROR_MESSAGE("Invalid Jupyter Lab version specified: " + versionStr +
                        " - assuming version " + DEFAULT_LAB_VERSION_STR);
      parseVersion(DEFAULT_LAB_VERSION_STR);
   }
}

LabVersion::LabVersion()
{
   std::string version = jupyter::options().labVersion();
   if (version == "auto")
   {
      // attempt to run jupyter version command to determine the version
      std::string versionCommand = jupyter::options().jupyterExe() + " " + jupyter::options().labCommand() + " --version";
      core::system::ProcessOptions options;
      options.threadSafe = true;
      core::system::SyncChildProcess child(versionCommand, options);

      core::system::ProcessResult result;
      Error error = child.run(std::string(), &result);
      if (error)
      {
         error.addProperty("description",
                           "Could not automatically determine Jupyter Lab version. "
                              "Assuming version " + DEFAULT_LAB_VERSION_STR);
         LOG_ERROR(error);
         parseVersion(DEFAULT_LAB_VERSION_STR);
         return;
      }

      if (result.exitStatus != 0)
      {
         LOG_ERROR_MESSAGE("Could not automatically determine Jupyter Lab version. Command " + versionCommand +
                           " failed with exit code " + safe_convert::numberToString(result.exitStatus) +
                           "\nStdout: " + result.stdOut + "\nStderr: " + result.stdErr);

         LOG_ERROR_MESSAGE("Assuming Jupyter Lab version " + DEFAULT_LAB_VERSION_STR);
         parseVersion(DEFAULT_LAB_VERSION_STR);
         return;
      }

      if (!result.stdErr.empty())
      {
         LOG_WARNING_MESSAGE("Jupyter Lab version command " + versionCommand +
                             " returned error output: "  + result.stdErr);
      }

      parseVersion(result.stdOut);
      return;
   }

   parseVersion(version);
}

core::system::Options labOptions()
{
   return s_labOptions;
}

core::system::Options notebookOptions()
{
   return s_notebookOptions;
}

std::vector<std::string> sessionClusters()
{
   return s_sessionClusters;
}

std::vector<std::string> adhocClusters()
{
   return s_adhocClusters;
}

std::set<std::string> sessionContainerImages()
{
   return s_sessionContainerImages;
}

std::set<std::string> adhocJobContainerImages()
{
   return s_adhocJobContainerImages;
}

LabVersion labVersion()
{
   static LabVersion version;
   return version;
}

Error initialize()
{
   ProgramStatus status = jupyter::options().read();
   if (status.exit())
      return systemError(boost::system::errc::protocol_error, ERROR_LOCATION);

   parseLabOptions();
   parseNotebookOptions();
   parseSessionClusters();
   parseAdhocClusters();
   parseSessionsContainerImages();
   parseAdhocJobsContainerImages();

   if (jupyter::options().labsEnabled() ||
       jupyter::options().notebooksEnabled())
   {
      http::AsyncUriHandlerFunction authFunc = &handleInvalidAuth;
      uri_handlers::addProxyHandler("/jupyter", auth::secureAsyncHttpHandler(session_proxy::proxyJupyterRequest,
                                                                             authFunc,
                                                                             true,
                                                                             true));
   }

   LabVersion version = labVersion();
   LOG_INFO_MESSAGE("Detected JupyterLab version " + version.toStr());

   return Success();
}

} // namespace jupyter
} // namespace server
} // namespace rstudio
