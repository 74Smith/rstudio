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

   void handleRequest(boost::shared_ptr<http::AsyncConnection> pConnection)
   {
      fulfillRequest(pConnection);
   }

private:

   void onModelFilesChanged(const std::vector<api::ChangeType>&)
   {

   }

   void fulfillRequest(boost::shared_ptr<http::AsyncConnection> pConnection)
   {
      // get hostPageUrl parameter
      std::string hostPageUrl = pConnection->request()
                                     .queryParamValue("hostPageUrl");
      if (hostPageUrl.empty())
      {
         pConnection->response().setError(http::status::BadRequest,
                                          "Missing hostPageUrl parameter");
         pConnection->writeResponse();
         return;
      }

      // return model
      std::stringstream str;
      json::writeFormatted(modelJson(hostPageUrl), str);
      pConnection->response().setBody(str);
      pConnection->writeResponse();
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

void handleGetModel(boost::shared_ptr<http::AsyncConnection> pConnection)
{
   modelRequestManager().handleRequest(pConnection);
}

void handleCreateNewSession(
            boost::shared_ptr<http::AsyncConnection> pConnection)
{
   std::string hostPageUrl = pConnection->request()
                                  .queryParamValue("hostPageUrl");
   if (hostPageUrl.empty())
   {
      pConnection->response().setError(http::status::BadRequest,
                                       "Missing hostPageUrl parameter");
      pConnection->writeResponse();
      return;
   }

   std::string newSessionURL;
   core::Error error = api::createNewSession(hostPageUrl, &newSessionURL);
   if (error)
   {
      pConnection->writeError(error);
   }
   else
   {
      std::stringstream str;
      json::writeFormatted(json::Value(newSessionURL), str);
      pConnection->response().setBody(str);
      pConnection->writeResponse();
   }
}

} // anonymous namespace


void apiRequestHandler(boost::shared_ptr<http::AsyncConnection> pConnection)
{
   // common headers for all api responses
   pConnection->response().setNoCacheHeaders();
   pConnection->response().setContentType("application/json");

   // dispatch method
   std::string method = pConnection->request().queryParamValue("method");
   if (method == "getModel")
   {
      handleGetModel(pConnection);
   }
   else if (method == "createNewSession")
   {
      handleCreateNewSession(pConnection);
   }
   else
   {
     pConnection->response().setError(http::status::BadRequest,
                                      "Method not found");
     pConnection->writeResponse();
   }
}


} // namespace home
} // namespace workspaces
} // namespace session
} // namespace rstudio
