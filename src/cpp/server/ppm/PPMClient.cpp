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
#include <core/FileSerializer.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/TcpIpBlockingClient.hpp>
#include <core/http/TcpIpBlockingClientSsl.hpp>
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
static boost::optional<core::FilePath> s_authKeyPath = boost::none;
static std::string s_reposConfCache = "";


PPMClient::PPMClient(const SendRequestFunction sendRequest,
                     const http::URL url, 
                     const boost::optional<FilePath> authKeyPath)
    : sendRequest_(sendRequest), url_(url), authKeyPath_(authKeyPath)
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

http::URL getPPMURL() 
{
   return s_ppmUrl;
}

boost::optional<core::FilePath> getPPMAuthKeyPath()
{
   return s_authKeyPath;
}

core::Result<PPMClient> ppmClient(http::URL ppmUrl, const boost::optional<core::FilePath> authKeyPath)
{
   std::string address = ppmUrl.hostname();
   std::string port = std::to_string(ppmUrl.port());
   bool isHttps = (ppmUrl.protocol() == "https");
   PPMClient client(
      [address, port, isHttps](http::Request& request, http::Response* pResponse) 
      { 
         Error err;
         if (isHttps)
         {
            err = core::http::sendSslRequest(
                        address,
                        port,
                        true, // verify SSL by default
                        kConnectTimeout,
                        request,
                        pResponse);
         }
         else {
            err = core::http::sendRequest(
                        address,
                        port,
                        kConnectTimeout,
                        request,
                        pResponse);
         } 
         return err;
      }, 
      ppmUrl, authKeyPath);
   
   return client;
}

Error loadReposConf(const http::URL& ppmUrl, 
                    const boost::optional<core::FilePath> authKeyPath = boost::none)
{
   core::Result<PPMClient> clientResult = ppmClient(ppmUrl, authKeyPath);
   if (!clientResult)
   {
      return clientResult.error();
   }
   
   PPMClient& client = clientResult.value();
   auto maybeRepos = client.listRepos(kRepositoryTypeR);
   if (!maybeRepos)
   {
      return maybeRepos.error();
   }

   // we have a valid list of repos - now we need to create the repos.conf file
   std::vector<Repo> repos = maybeRepos.value();
   if (repos.empty())
   {
      // no repos found - we will return an empty repos.conf file
      LOG_WARNING_MESSAGE("No R repos found in PPM: " + ppmUrl.absoluteURL());
      s_reposConfCache = "";
      return Success();
   }
   
   // we only use the first repo in the list for the repos.conf file - this is also "renamed" to CRAN which ends up as the
   // default repo in the rstudio IDE.
   Repo firstRepo = repos[0];
   LOG_INFO_MESSAGE("Found " + std::to_string(repos.size()) + " repos from PPM. Using " + firstRepo.name + " at " + firstRepo.url);
   std::string repoList = "CRAN=" + firstRepo.url + "/latest\n";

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
   Error error = loadReposConf(s_ppmUrl, s_authKeyPath);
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

   // if url has a trailing slash, remove it
   if (boost::algorithm::ends_with(ppmUrl, "/"))
   {
      boost::algorithm::erase_last(ppmUrl, "/");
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

   // if we are able to read the auth key file, we will use it
   FilePath authKeyPath = getServerPathOption(kPositPackageManagerApiKeyPath);
   bool isReadable;
   Error error = authKeyPath.isReadable(isReadable);
   if (!error && isReadable)
   {
      s_authKeyPath = authKeyPath;
   }

   // try to get the repos from the PPM - this will fail early if we can't connect to ppm
   error = loadReposConf(s_ppmUrl, s_authKeyPath);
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

core::Result<std::vector<Repo>> PPMClient::listRepos(const std::string type) const
{
   http::Request getRequest;
   getRequest.setMethod("GET");
   getRequest.setUri(url_.absoluteURL() + "/__api__/repos?type=" + type);
   getRequest.setHeader("Content-Type", "application/json");
   getRequest.setHeader("Accept", "application/json");
   getRequest.setHeader("Host", url_.hostname() + ":" + std::to_string(url_.port()));

   if (authKeyPath_)
   {
      std::string authKey;
      Error error = readStringFromFile(authKeyPath_.value(), &authKey);
      if (error)
      {
         // skip adding auth key if we can't read the file and just error - in general this 
         // shouldn't happen the file is checked at startup.
         LOG_ERROR_MESSAGE("Posit Package Manager API key at " + authKeyPath_.value().getAbsolutePath() + " is not readable");
      } else {
         std::string authToken;
         core::base64::encode("__token__:" + authKey, &authToken);
         std::string authHeader = "Basic " + authToken;
         getRequest.setHeader("Authorization", authHeader);
      }
   }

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
      error.addProperty("response", response.body());
      error.addProperty("url", url_.absoluteURL() + "/__api__/repos?type=" + type);
      error.addProperty("statusCode", std::to_string(response.statusCode()));
      return Unexpected(error);
   }

   // we expect an array of repo objects - but we only return the first unhidden one.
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


core::Result<bool> PPMClient::statusCheck() const {
   http::Request getRequest;
   getRequest.setMethod("GET");
   getRequest.setUri(url_.absoluteURL() + "/__api__/status");
   getRequest.setHeader("Content-Type", "application/json");
   getRequest.setHeader("Accept", "application/json");
   getRequest.setHeader("Host", url_.hostname() + ":" + std::to_string(url_.port()));

   // Add authentication if available
   if (authKeyPath_)
   {
      std::string authKey;
      Error error = readStringFromFile(authKeyPath_.value(), &authKey);
      if (!error)
      {
         std::string authToken;
         core::base64::encode("__token__:" + authKey, &authToken);
         std::string authHeader = "Basic " + authToken;
         getRequest.setHeader("Authorization", authHeader);
      }
      else
      {
         LOG_WARNING_MESSAGE("Could not read auth key from " + 
                            authKeyPath_.value().getAbsolutePath());
      }
   }

   http::Response response;
   Error error = sendRequest_(getRequest, &response);

   if (error)
   {
      LOG_ERROR_MESSAGE("Failed to connect to PPM for status check: " + 
                        error.getSummary());
      return Unexpected(error);
   }

   // Simply check if status code is 200 OK
   if (response.statusCode() == http::status::Ok)
   {
      return true;
   }
   else
   {
      Error err = Error(boost::system::errc::protocol_error, ERROR_LOCATION);
      err.addProperty("message", 
                     "Posit Package Manager status check failed with status code " + 
                     std::to_string(response.statusCode()));
      err.addProperty("url", url_.absoluteURL() + "/__api__/status");
      return Unexpected(err);
   }
}

} // namespace ppm
} // namespace server
} // namespace rstudio