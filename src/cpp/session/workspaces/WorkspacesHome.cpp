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

namespace {

void handleGetModel(const core::http::Request& request, core::http::Response* pResponse)
{
   // get parameter
   std::string hostPageUrl = request.queryParamValue("hostPageUrl");

   // object to retrn
   json::Object modelJson;

   // configuration
   using namespace session::workspaces;
   json::Object configJson;
   configJson["config"] = api::getConfig();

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

   // return model
   std::stringstream str;
   json::writeFormatted(modelJson, str);
   pResponse->setBody(str);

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
