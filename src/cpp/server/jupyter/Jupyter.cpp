/*
 * Jupyter.cpp
 *
 * Copyright (C) 2019 by RStudio, Inc.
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

#include <server/auth/ServerSecureUriHandler.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/ServerUriHandlers.hpp>

#include "../ServerJobLauncher.hpp"

#include <boost/algorithm/string.hpp>

#include <core/Error.hpp>

using namespace rstudio::core ;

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

} // anonymous namespace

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
      uri_handlers::addProxyHandler("/jupyter", auth::secureAsyncHttpHandler(session_proxy::proxyJupyterRequest));
   }

   return Success();
}

} // namespace jupyter
} // namespace server
} // namespace rstudio
