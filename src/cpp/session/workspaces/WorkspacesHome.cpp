/*
 * WorkspacesHome.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "WorkspacesHome.hpp"

#include <core/Error.hpp>
#include <core/PeriodicCommand.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/json/Json.hpp>

#include <session/SessionWorkspaces.hpp>

#include "WorkspacesApi.hpp"
#include "WorkspacesServer.hpp"

using namespace rstudio::core ;

namespace rstudio {
namespace session {
namespace workspaces {
namespace home {

// TODO: deal with the fact that hostPageUrl can be different. eliminate hostPageUrl???
// TODO: verify that all of the file monitoring hooks work (did sessions already)
// TODO: dump model data into home page
// TODO: correct encoding of jquery parameters


namespace {

class ModelRequestManager : boost::noncopyable
{
private:
   friend ModelRequestManager& modelRequestManager();
   ModelRequestManager()
      : lastUpdate_(0), fulfillRequestsTime_(0)
   {
      // monitor filesystem changes (any changes force fulfillment of all
      // pending requests)
      using namespace boost;
      api::monitorChanges(
         bind(&ModelRequestManager::onModelFilesChanged, this, _1)
      );

      // schedule a timer to check whether it's time to fullfill any pendings
      // requests (we always fulfill requests after 30 seconds even if
      // there are no changes in the filesystem -- this is essentially our
      // "long poll" time)
      workspaces::server().addScheduledCommand(shared_ptr<ScheduledCommand>(
         new PeriodicCommand(posix_time::milliseconds(500),
                             bind(&ModelRequestManager::onTimer, this),
                             false))
      );
   }

public:

   void handleRequest(boost::shared_ptr<http::AsyncConnection> pConnection)
   {
      // start by putting the request in the deferred pool (might get
      // immediately fulfilled below depending on the timestamp)
      pendingRequests_.push_back(pConnection);

      // get the timestamp sent from the client
      double timestamp = pConnection->request()
                              .queryParamValue<double>("timestamp", 0);

      // check for whether we need to fulfill this request right away
      if (timestamp == 0           || // client's first request
          lastUpdate_ == 0         || // server's first request
          timestamp < lastUpdate_)    // client behind server
      {
         fulfillRequestsAfterSeconds(0);
      }

      // otherwise establish a time to fulfill requests if one isn't already
      // established (fulfill requests in 30 seconds if no changes in the
      // filesystem occur in the meantime -- this is our "long poll" time)
      else if (fulfillRequestsTime_ == 0)
      {
         fulfillRequestsAfterSeconds(30);
      }
   }

private:

   // if any of the underlying files change then fulfill all pending requests
   void onModelFilesChanged(const std::vector<api::ChangeType>&)
   {
      fulfillRequestsAfterSeconds(0);
   }

   // check whether we need to fulfill all pending requests (do we have
   // client(s) with pending requests and is the current time after
   // the time when we should be fulfilling those requests)
   bool onTimer()
   {
      double now = date_time::millisecondsSinceEpoch();

      if (havePendingRequests() && (now > fulfillRequestsTime_))
         fulfillRequests();

      return true;
   }


   // fulfill all requests after the specified number of seconds
   void fulfillRequestsAfterSeconds(double seconds)
   {
      fulfillRequestsTime_ = date_time::millisecondsSinceEpoch() +
                             (seconds * 1000);
   }

   void fulfillRequests()
   {
      // reset our fulfill all requests timer (will be reset the
      // next time a client sends a request)
      fulfillRequestsTime_ = 0;

      // bail if there are no pending requests
      if (!havePendingRequests())
         return;

      // get hostPageUrl parameter
      std::string hostPageUrl = pendingRequests_[0]->request()
                                     .queryParamValue("hostPageUrl");

      // establish the lastUpdate_ time
      lastUpdate_ = date_time::millisecondsSinceEpoch();

      // get the model
      json::Object modelJson = readModel(hostPageUrl, lastUpdate_);

      // fulfill all pending requests then clear them
      std::for_each(pendingRequests_.begin(),
                    pendingRequests_.end(),
                    boost::bind(&ModelRequestManager::fulfillRequest,
                                this, modelJson, _1));
      pendingRequests_.clear();
   }

   void fulfillRequest(const json::Object& modelJson,
                       boost::shared_ptr<http::AsyncConnection> pConnection)
   {
      std::stringstream str;
      json::writeFormatted(modelJson, str);
      pConnection->response().setBody(str);
      pConnection->writeResponse();
   }

   json::Object readModel(const std::string& hostPageUrl, double timestamp)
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
      modelJson["timestamp"] = timestamp;

      return modelJson;
   }

   bool havePendingRequests()
   {
      return !pendingRequests_.empty();
   }

private:
   double lastUpdate_;
   double fulfillRequestsTime_;
   std::vector<boost::shared_ptr<http::AsyncConnection> > pendingRequests_;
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

void initialize()
{
   // force creation of ModelRequestManager
   modelRequestManager();
}


} // namespace home
} // namespace workspaces
} // namespace session
} // namespace rstudio
