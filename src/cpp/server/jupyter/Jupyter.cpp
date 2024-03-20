/*
 * Jupyter.cpp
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

#include <server/jupyter/Jupyter.hpp>

#include <core/RegexUtils.hpp>
#include <core/http/HeaderCookieConstants.hpp>
#include <core/system/PosixChildProcess.hpp>

#include <shared_core/SafeConvert.hpp>

#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerSecureUriHandler.hpp>
#include <server/session/ServerSessionProxy.hpp>
#include <server/ServerUriHandlers.hpp>

#include <session/SessionConstants.hpp>

#include "../ServerJobLauncher.hpp"

#include <boost/algorithm/string.hpp>

#include <shared_core/Error.hpp>

#include "server-config.h"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace jupyter {

const std::string JupyterVersion::DEFAULT_LAB_VERSION = "3.0.0";
const std::string JupyterVersion::DEFAULT_NOTEBOOK_VERSION = "6.2.0";
const int MAX_NOTEBOOK_MAJOR = 6;

namespace {

core::system::Options s_labOptions;
core::system::Options s_notebookOptions;

std::vector<std::string> s_sessionClusters;
std::vector<std::string> s_adhocClusters;

std::set<std::string> s_sessionContainerImages;
std::set<std::string> s_adhocJobContainerImages;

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

bool JupyterVersion::operator==(const JupyterVersion& other) const
{
   return versionMajor() == other.versionMajor() &&
          versionMinor() == other.versionMinor() &&
          versionPatch() == other.versionPatch();
}

bool JupyterVersion::operator<(const JupyterVersion& other) const
{
   if (versionMajor() == other.versionMajor())
   {
      if (versionMinor() == other.versionMinor())
         return versionPatch() < other.versionPatch();
      else
         return versionMinor() < other.versionMinor();
   }
   else
      return versionMajor() < other.versionMajor();
}

bool JupyterVersion::operator<=(const JupyterVersion& other) const
{
   return !(*this > other);
}

bool JupyterVersion::operator>(const JupyterVersion& other) const
{
   return other < *this;
}

bool JupyterVersion::operator>=(const JupyterVersion& other) const
{
   return !(*this < other);
}

std::string JupyterVersion::toStr() const
{
   return safe_convert::numberToString(versionMajor()) + "." +
          safe_convert::numberToString(versionMinor()) + "." +
          safe_convert::numberToString(versionPatch());
}

void JupyterVersion::parseVersion(const std::string& versionStr,
                                  const std::string& defaultVersion)
{
   boost::smatch match;
   boost::regex versionRegex("^([\\d]+)(?:.([\\d]+))?(?:.([\\d]+))?");
   if (regex_utils::search(versionStr.begin(), versionStr.end(), match, versionRegex))
   {
      versionMajor_ = safe_convert::stringTo(match[1], 0);
      versionMinor_ = safe_convert::stringTo(match[2], 0);
      versionPatch_ = safe_convert::stringTo(match[3], 0);
   }
   else
   {
      if (defaultVersion.empty())
      {
         isValid_ = false;
         LOG_ERROR_MESSAGE("Fatal error parsing Jupyter version: " + versionStr);
         return;
      }

      LOG_ERROR_MESSAGE("Invalid Jupyter version specified: " + versionStr +
                        " - assuming version " + defaultVersion);
      parseVersion(defaultVersion);
   }
}

void JupyterVersion::initialize(const JupyterVersionInfo& info)
{
   isValid_ = true;
   versionMajor_ = versionMinor_ = versionPatch_ = 0;

   if (info.version == "auto")
   {
      // attempt to run jupyter version command to determine the version
      std::string versionCommand = info.jupyterExe + " " + info.jupyterCommand + " --version";
      core::system::ProcessOptions options;
      options.threadSafe = true;
      core::system::SyncChildProcess child(versionCommand, options);

      core::system::ProcessResult result;
      Error error = child.run(std::string(), &result);
      if (error)
      {
         error.addProperty("description",
                           "Could not automatically determine Jupyter " + info.friendlyName + " version. "
                              "Assuming version " + info.defaultVersion);
         LOG_ERROR(error);
         parseVersion(info.defaultVersion);
         return;
      }

      if (result.exitStatus != 0)
      {
         LOG_ERROR_MESSAGE("Could not automatically determine Jupyter " + info.friendlyName + " version. Command " + versionCommand +
                           " failed with exit code " + safe_convert::numberToString(result.exitStatus) +
                           "\nStdout: " + result.stdOut + "\nStderr: " + result.stdErr);

         LOG_ERROR_MESSAGE("Assuming Jupyter " + info.friendlyName + " version " + info.defaultVersion);
         parseVersion(info.defaultVersion);
         return;
      }

      if (!result.stdErr.empty())
      {
         LOG_WARNING_MESSAGE("Jupyter " + info.friendlyName + " version command " + versionCommand +
                             " returned error output: "  + result.stdErr);
      }

      parseVersion(result.stdOut, info.defaultVersion);
      return;
   }

   parseVersion(info.version);
}

JupyterVersion::JupyterVersion(const JupyterVersionInfo& info)
{
   initialize(info);
}


std::string getExe()
{

   // prefer env val
   std::string envVal = core::system::getenv(kJupyterPathEnvVar);
   if (!envVal.empty() && FilePath(envVal).exists())
   {
      return envVal;
   }

   // use exe 
   if (FilePath(options().jupyterExe()).exists()) {
      return options().jupyterExe();
   }

   // use PATH
   FilePath jupyterOnPath;
   Error error = core::system::findProgramOnPath(kJupyterExecutableName, &jupyterOnPath);
   if (error)
   {
      jupyterOnPath = FilePath();
   }
   if (jupyterOnPath.exists()) {
      return jupyterOnPath.getAbsolutePath();
   }

   return "";
}

bool validInstallation()
{
   return getExe() != "";
}

JupyterVersion::JupyterVersion(JupyterSessionType sessionType)
{
   JupyterVersionInfo info;
   info.jupyterExe = getExe();

   if (sessionType == JupyterSessionType::LAB)
   {
      info.version = jupyter::options().labVersion();
      info.jupyterCommand = jupyter::options().labCommand();
      info.defaultVersion = DEFAULT_LAB_VERSION;
      info.friendlyName = "Lab";
   }
   else
   {
      info.version = jupyter::options().notebookVersion();
      info.jupyterCommand = jupyter::options().notebookCommand();
      info.defaultVersion = DEFAULT_NOTEBOOK_VERSION;
      info.friendlyName = "Notebook";
   }

   initialize(info);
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

JupyterVersion labVersion()
{
   static JupyterVersion version(JupyterSessionType::LAB);
   return version;
}

JupyterVersion notebookVersion()
{
   static JupyterVersion version(JupyterSessionType::NOTEBOOK);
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

   const bool isValidInstallation = validInstallation();
   const bool labsEnabled = options().labsEnabled();
   const bool nbEnabled = options().notebooksEnabled();

   if (isValidInstallation && labsEnabled)
   {
      JupyterVersion version = labVersion();
      if (!version.isValid())
      {
         return Error(boost::system::errc::invalid_argument,
                      "Invalid JupyterLab version specified. Please specify a 3-part version number (e.g., 3.0.0)",
                      ERROR_LOCATION);
      }
      LOG_INFO_MESSAGE("Detected JupyterLab version " + version.toStr());
   }

   if (isValidInstallation && nbEnabled)
   {
      JupyterVersion version = notebookVersion();
      if (!version.isValid())
      {
         return Error(boost::system::errc::invalid_argument,
                      "Invalid Jupyter Notebook version specified. Please specify a 3-part version number (e.g., 6.2.0)",
                      ERROR_LOCATION);
      }
      LOG_INFO_MESSAGE("Detected Jupyter Notebook version " + version.toStr());
      if (version.versionMajor() > MAX_NOTEBOOK_MAJOR)
      {
         LOG_WARNING_MESSAGE("Jupyter Notebook sessions require Jupyter Notebook 6.x, \
but Jupyter Notebook " + version.toStr() + " was detected. To disable Jupyter Notebook \
sessions, set notebooks-enabled=0 in jupyter.conf.");
      }
      else if (getExe().find("3.12") != std::string::npos)
      {
         LOG_INFO_MESSAGE("It looks like Jupyter Notebook sessions have been configured with \
Python 3.12. As of the " RSTUDIO_VERSION " release, Python 3.12 was not compatible with Jupyter \
Notebook 6. Instead, we recommend configuring JupyterLab 4 sessions.");
      }
   }

   if (!isValidInstallation && (labsEnabled || nbEnabled))
   {
      std::string sessions = labsEnabled ? "JupyterLab" : "";
      sessions += (nbEnabled ? ((sessions.empty() ? "" : " and ") + std::string("Jupyter Notebook")) : "");

      std::string disable = labsEnabled ? "labs-enabled=0" : "";
      if (nbEnabled && !disable.empty())
         disable += " and notebooks-enabled=0, respectively,";
      else if (nbEnabled)
         disable = "notebooks-enabled=0";

      std::string errMsg = sessions + " sessions are enabled but the Jupyter installation is not valid. \
To install Jupyter please follow the instructions in the Administration Guide: https://docs.posit.co/ide/server-pro/integration/jupyter-standalone.html. \
To disable " + sessions + " sessions, set " + disable + " in jupyter.conf.";

      LOG_WARNING_MESSAGE(errMsg);
   }

   if (labsEnabled || nbEnabled)
   {
      http::AsyncUriHandlerFunction authFunc = &handleInvalidAuth;
      uri_handlers::addProxyHandler("/jupyter", auth::secureAsyncHttpHandler(session_proxy::proxyJupyterRequest,
                                                                             authFunc,
                                                                             true,
                                                                             true));
   }

   return Success();
}

} // namespace jupyter
} // namespace server
} // namespace rstudio
