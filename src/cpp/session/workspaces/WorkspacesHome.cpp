/*
 * WorkspacesHome.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "WorkspacesHome.hpp"

#include <core/Error.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/json/Json.hpp>

#include <session/SessionWorkspaces.hpp>

#include "WorkspacesApi.hpp"

using namespace rstudio::core ;

namespace rstudio {
namespace session {
namespace workspaces {
namespace home {

/*

- setup file monitors on all of the directories

- class ModelRequestManager
     bool initialized_
     time lastUpdate_
     vector<HttpConnection> pendingRequests_;
     timer deferTimer_

 if a request comes in and we aren't yet initialized then defer
 if a request comes in with a timestamp >= lastUpdate_ then defer
 if a request comes in with an earier update time then answer immediately

 deferred request:

    if no deferTimer then
        create a deferTimer (30 seconds total, configurable)
    else
        join existing

    on deferTimer:
      if initialized
         if defer period expired
            fulfill
         else if update time changed:
            fulfill
         else
            reschedule timer (t + 100ms)
      else
         reschedule timer (t + 100ms)

  note that we can be selective about what triggers update time
    (i.e. only running status on sessions)

 client side:
   continuously poll for the model
   successful request for model establishes last "timestamp"
     passed to subsequent poll requests
*/

namespace {

class ModelRequestManager : boost::noncopyable
{
private:
   friend ModelRequestManager& modelRequestManager();
   ModelRequestManager()
   {
      api::monitorChanges(
        boost::bind(&ModelRequestManager::onModelFilesChanged, this, _1));
   }

public:

   void handleRequest(const core::http::Request& request,
                      core::http::Response* pResponse)
   {
      std::string hostPageUrl = request.queryParamValue("hostPageUrl");

      std::stringstream str;
      json::writeFormatted(modelJson(hostPageUrl), str);
      pResponse->setBody(str);
   }

private:

   void onModelFilesChanged(const std::vector<api::ChangeType>&)
   {

   }

   json::Object modelJson(const std::string& hostPageUrl)
   {
      // object to retrn
      json::Object modelJson;

      // configuration
      using namespace session::workspaces;
      modelJson["config"] = api::getConfig();

      // active sessions
      modelJson["sessions"] = api::getActiveSessions(hostPageUrl);

      // recent projects
      json::Array projectsJson;
      Error error = api::getRecentProjects(&projectsJson);
      if (error)
         LOG_ERROR(error);
      modelJson["projects"] = projectsJson;

      // shared projects
      json::Array sharedProjectsJson;
      error = api::getSharedProjects(15, &sharedProjectsJson);
      modelJson["shared_projects"] = sharedProjectsJson;
      if (error)
         LOG_ERROR(error);

      // recently published
      json::Array recentlyPublishedJson;
      error = api::getRecentlyPublished(15, &recentlyPublishedJson);
      if (error)
         LOG_ERROR(error);
      modelJson["recently_published"] = recentlyPublishedJson;

      // timestamp
      modelJson["timestamp"] = date_time::millisecondsSinceEpoch();

      return modelJson;
   }

private:

};

ModelRequestManager& modelRequestManager()
{
   static ModelRequestManager instance;
   return instance;
}

void handleGetModel(const core::http::Request& request, core::http::Response* pResponse)
{
   modelRequestManager().handleRequest(request, pResponse);
}

void handleCreateNewSession(const core::http::Request& request, core::http::Response* pResponse)
{
    std::string hostPageUrl = request.queryParamValue("hostPageUrl");
    if (hostPageUrl.empty())
    {
        Error error = Error(json::errc::ParamInvalid, ERROR_LOCATION);
        error.addProperty("parameter", "hostPageUrl");
        pResponse->setError(error);
    }

    std::string newSessionURL;
    core::Error error = session::workspaces::api::createNewSession(hostPageUrl, &newSessionURL);
    if (error)
    {
        pResponse->setError(error);
    }
    else
    {
        std::stringstream str;
        json::writeFormatted(json::Value(newSessionURL), str);
        pResponse->setBody(str);
    }
}

void handleGetActiveSessions(const core::http::Request& request, core::http::Response* pResponse)
{
    std::string hostPageUrl = request.queryParamValue("hostPageUrl");
    json::Array activeSessions = session::workspaces::api::getActiveSessions(hostPageUrl);
    std::stringstream str;
    json::writeFormatted(activeSessions, str);
    pResponse->setBody(str);
}

} // anonymous namespace


void apiRequestHandler(const core::http::Request& request,
                       core::http::Response* pResponse)
{
   // common headers for all api responses
   pResponse->setNoCacheHeaders();
   pResponse->setContentType("application/json");

   // dispatch method
   std::string method = request.queryParamValue("method");
   if (method == "getModel")
   {
      handleGetModel(request, pResponse);
   }
   else if (method == "getActiveSessions")
   {
      handleGetActiveSessions(request, pResponse);
   }
   else if (method == "createNewSession")
   {
      handleCreateNewSession(request, pResponse);
   }
   else
   {
     pResponse->setError(http::status::BadRequest,"Method not found");
   }
}


} // namespace home
} // namespace workspaces
} // namespace session
} // namespace rstudio
