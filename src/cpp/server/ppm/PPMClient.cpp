/*
 * PPMClient.cpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */
#include "PPMClient.hpp"

#include <boost/algorithm/string.hpp>
#include <boost/system/errc.hpp>

#include <core/Base64.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/TcpIpBlockingClient.hpp>
#include <core/http/URL.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/Log.hpp>
#include <core/PeriodicCommand.hpp>
#include <core/StringUtils.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerScheduler.hpp>

#include <shared_core/json/Json.hpp>

namespace rstudio {
namespace server {
namespace ppm {

using namespace rstudio::core;

static const boost::posix_time::seconds kConnectTimeout(5);
static const int secondBetweenRuns = 600; // 10 minutes

// Cached value for the contents of the repos.conf file 
static http::URL s_ppmUrl;
static std::string s_reposConfCache = "";


PPMClient::PPMClient(SendRequestFunction sendRequest, http::URL url)
    : sendRequest_(sendRequest), url_(url)
{
}

bool usingPPM() 
{
   std::string ppmUrl = getServerStringOption(kPositPackageManagerUrl);
   return !ppmUrl.empty();
}

std::string getReposConf()
{
   return s_reposConfCache;
}

core::Result<PPMClient> ppmClient(http::URL ppmUrl)
{
   std::string address = ppmUrl.hostname();
   std::string port = std::to_string(ppmUrl.port());
   PPMClient client(
      [address, port](http::Request& request, http::Response* pResponse) 
      { 
         return core::http::sendRequest(
            address,
            port,
            kConnectTimeout,
            request,
            pResponse);
      }, 
      ppmUrl);
   
   return client;
}

Error loadReposConf(const http::URL& ppmUrl)
{
   core::Result<PPMClient> clientResult = ppmClient(ppmUrl);
   if (!clientResult)
   {
      return clientResult.error();
   }
   
   PPMClient& client = clientResult.value();
   auto maybeRepos = client.listRepos();
   if (!maybeRepos)
   {
      return maybeRepos.error();
   }

   // we have a valid list of repos - now we need to create the repos.conf file
   std::vector<Repo> repos = maybeRepos.value();
   LOG_INFO_MESSAGE("Found " + std::to_string(repos.size()) + " repos from PPM");
   std::string repoList = "";
   for (const Repo& repo : repos)
   {
      if (repo.type == "Python") {
         // skip python repos 
         LOG_DEBUG_MESSAGE("Ignoring python repo " + repo.name + " when creating a repos.conf file.");
         continue;
      }
      repoList += repo.toIniString() + "\n";
   }

   std::string encodedRepoList;
   Error error = core::base64::encode(repoList, &encodedRepoList);
   if (error)
   {
      return error;
   }

   // store the encoded repos.conf file in a static variable
   s_reposConfCache =  encodedRepoList;

   return Success();
}

bool tryLoadReposConf() 
{
   Error error = loadReposConf(s_ppmUrl);
   if (error)
   {
      // error could be a network error - so we will log and try again later.
      LOG_ERROR_MESSAGE("Failed to load repos from PPM: " + error.getSummary());
   }
   return true;
}


core::Error initialize()
{
   std::string ppmUrl = getServerStringOption(kPositPackageManagerUrl);
   if (ppmUrl.empty())
   {
      LOG_INFO_MESSAGE("Not using Posit Package Manager because " + std::string(kPositPackageManagerUrl) + " is empty.");
      return Success();
   } 

   // store the url as a static object
   LOG_INFO_MESSAGE("Loading repos from Posit Package Manager at " + ppmUrl);
   http::URL url(ppmUrl);
   if (!url.isValid())
   {
      LOG_ERROR_MESSAGE("Failed to parse Posit Package Manager URL: " + ppmUrl);
      Error err = Error(boost::system::errc::invalid_argument, ERROR_LOCATION);
      err.addProperty("message", "Invalid URL format");
      return err;
   } 
   s_ppmUrl = url;

   // try to get the repos from the PPM - this will fail early if we can't connect to ppm
   Error error = loadReposConf(s_ppmUrl);
   if (error)
   {
      LOG_ERROR_MESSAGE("Failed to load repos from Posit Package Manager: " + error.getSummary());
      return error;
   } 

   // in the background we will update the repo list periodically
   scheduler::addCommand(boost::shared_ptr<ScheduledCommand>(
      new PeriodicCommand(boost::posix_time::seconds(secondBetweenRuns),
                        boost::bind(tryLoadReposConf),
                        false)));

   return Success();
}


core::Error malformedPPMError(core::ErrorLocation loc, const std::string& message)
{
   auto err = Error(boost::system::errc::protocol_error, loc);
   err.addProperty("message", message);
   return err;
}

core::Result<std::vector<Repo>> PPMClient::listRepos() const
{
   http::Request getRequest;
   getRequest.setMethod("GET");
   getRequest.setUri(url_.absoluteURL() + "/__api__/repos");
   getRequest.setHeader("Content-Type", "application/json");
   getRequest.setHeader("Accept", "application/json");

   // TODO: add auth header if API key is needed.
   // https://github.com/rstudio/rstudio-pro/issues/8091

   http::Response response;

   Error error = sendRequest_(getRequest, &response);

   if (error)
   {
      return Unexpected(error);
   }

   if (response.statusCode() != http::status::Ok)
   {
      Error err = Error(boost::system::errc::protocol_error, ERROR_LOCATION);
      err.addProperty("message",
                      "Unable to find repos " +
                      std::to_string(response.statusCode()) + ": " +
                      response.body());
      return Unexpected(err);
   }

   // Parse the response
   json::Array result;
   error = result.parse(response.body());
   if (error)
   {
      return Unexpected(error);
   }

   std::vector<Repo> repos;
   json::Array resources = result.getArray();
   for (size_t i = 0; i < resources.getSize(); ++i)
   {
      if (!resources[i].isObject())
      {
         auto err = Error(boost::system::errc::protocol_error, ERROR_LOCATION);
         err.addProperty("message", resources[i].write());
         return Unexpected(err);
      }
      json::Object repoObj = resources[i].getObject();
      Repo repo;
      bool hidden;
      error = json::readObject(repoObj,
                               "id", repo.id,
                               "name", repo.name,
                               "type", repo.type,
                               "hidden", hidden);
      if (error)
      {
         return Unexpected(error);
      }

      if (hidden)
      {
         LOG_DEBUG_MESSAGE("Ignoring hidden repo " + repo.name);
         continue;
      }

      repo.url = url_.absoluteURL() + "/" + repo.name;

      repos.push_back(repo);
   }

   return repos;
}

} // namespace ppm
} // namespace server
} // namespace rstudio