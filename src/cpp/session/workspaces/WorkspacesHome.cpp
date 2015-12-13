/*
 * WorkspacesHome.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "WorkspacesHome.hpp"
#include "WorkspacesApi.hpp"

#include <core/Error.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/json/Json.hpp>

#include <session/SessionWorkspaces.hpp>

using namespace rstudio::core ;

namespace rstudio {
namespace session {
namespace workspaces {
namespace home {

namespace {

void handleInitialize(core::http::Response* pResponse)
{
   // form response
   json::Object responseJson;
   responseJson["message"] = "Hello from the API!";

   // write response to string and return it
   std::stringstream str;
   json::writeFormatted(responseJson, str);
   pResponse->setBody(str);
}

void handleGetConfig(core::http::Response* pResponse)
{
    json::Object responseJson;
    responseJson["reuseIdleSessionsForProjectLinks"] = json::Value(session::workspaces::api::getReuseSessionsForProjectLinks());

    std::stringstream str;
    json::writeFormatted(json::Value(responseJson), str);
    pResponse->setBody(str);

}

void handleGetRecentProjects(const core::http::Request& request, core::http::Response* pResponse)
{
    json::Array recentProjectsArray;
    core::Error error = session::workspaces::api::getRecentProjects(&recentProjectsArray);
    if (error)
    {
        pResponse->setError(error);
    }
    else
    {
        std::stringstream str;
        json::writeFormatted(json::Value(recentProjectsArray), str);
        pResponse->setBody(str);
    }
}

void handleGetSharedProjects(const core::http::Request& request, core::http::Response* pResponse)
{
    unsigned int maxRecords = 1024;
    std::string maxRecordsString = request.queryParamValue("maxRecords");
    if (!maxRecordsString.empty())
    {
        errno = 0;
        char *endPtr;
        long val = strtol(maxRecordsString.c_str(), &endPtr, 10);
        if (!(errno == ERANGE || errno != 0 || *endPtr != '\0'))
        {
            maxRecords = (int)val;
        }
    }
    json::Array sharedProjectsArray;
    core::Error error = session::workspaces::api::getSharedProjects(maxRecords, &sharedProjectsArray);
    if (error)
    {
        pResponse->setError(error);
    }
    else
    {
        std::stringstream str;
        json::writeFormatted(json::Value(sharedProjectsArray), str);
        pResponse->setBody(str);
    }
}

void handleGetRecentlyPublished(const core::http::Request& request, core::http::Response* pResponse)
{
    unsigned int maxRecords = 1024;
    std::string maxRecordsString = request.queryParamValue("maxRecords");
    if (!maxRecordsString.empty())
    {
        if (!maxRecordsString.empty())
        {
            errno = 0;
            char *endPtr;
            long val = strtol(maxRecordsString.c_str(), &endPtr, 10);
            if (!(errno == ERANGE || errno != 0 || *endPtr != '\0'))
            {
                maxRecords = (int)val;
            }
        }
    }
    json::Array recentlyPublishedArray;
    core::Error error = session::workspaces::api::getRecentlyPublished(maxRecords, &recentlyPublishedArray);
    if (error)
    {
        pResponse->setError(error);
    }
    else
    {
        std::stringstream str;
        json::writeFormatted(json::Value(recentlyPublishedArray), str);
        pResponse->setBody(str);
    }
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
    if (method == "initialize")
    {
        handleInitialize(pResponse);
    }
    else if (method == "getActiveSessions")
    {
        handleGetActiveSessions(request, pResponse);
    }
    else if (method == "createNewSession")
    {
        handleCreateNewSession(request, pResponse);
    }
    else if (method == "getRecentProjects")
    {
        handleGetRecentProjects(request, pResponse);
    }
    else if (method == "getSharedProjects")
    {
        handleGetSharedProjects(request, pResponse);
    }
    else if (method == "getRecentlyPublished")
    {
        handleGetRecentlyPublished(request, pResponse);
    }
    else if (method == "getConfig")
    {
        handleGetConfig(pResponse);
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
