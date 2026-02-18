/*
 * AdminUtils.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <admin/AdminUtils.hpp>

#include <iostream>

#include <boost/format.hpp>
#include <boost/date_time/c_local_time_adjustor.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <core/FileSerializer.hpp>
#include <core/DateTime.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/http/HeaderCookieConstantsOverlay.hpp>
#include <core/http/Request.hpp>
#include <core/text/TemplateFilter.hpp>
#include <core/json/JsonRpc.hpp>

#include <server_core/sessions/SessionLocalStreams.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>

#include <monitor/rrd/RRDGraph.hpp>

#include <admin/AdminOptions.hpp>

#include <admin/AdminConstants.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace admin {
namespace utils {

using namespace rstudio::core;

core::system::ProcessSupervisor& processSupervisor()
{
   static core::system::ProcessSupervisor instance;
   return instance;
}

monitor::rrd::RRDGraph& rrdGraph()
{
   using namespace monitor::rrd;
   static RRDGraph* pInstance = NULL;
   if (pInstance == NULL)
   {
      pInstance = new RRDGraph(options().rrdRrdtoolBinary(),
                               options().rrdPath().getAbsolutePath(),
                               &processSupervisor());
   }
   return *pInstance;
}

bool isRequestFromSuperuser(const core::http::Request& request)
{
   return request.headerValue(kAdminSuperuserHeader) == "1";
}

bool canLoginAsUser(const http::Request &request)
{
   return request.headerValue(kAdminLoginAsUserHeader) == "1";
}

std::string importChartsHTML()
{
   std::ostringstream ostr;
   std::map<std::string,std::string> vars;
   FilePath chartTemplate = rstudio::admin::options().wwwPath().completeChildPath("templates/charts.html");
   Error error = core::text::renderTemplate(chartTemplate, vars, ostr);
   if (error)
   {
      LOG_ERROR(error);
      return std::string();
   }
   ostr << "<script src=\"js/admin-charts.js\"></script>" << std::endl;
   return ostr.str();
}

void licenseUsageHandler(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::Value result;
   FilePath socketPath(core::system::getenv(kServerRpcSocketPathEnvVar));
   Error error = core::socket_rpc::invokeRpc(socketPath,
                                             "/user-licensing-limits",
                                             json::Object(),
                                             &result);
   if (!error)
   {
      json::JsonRpcResponse response;
      if (response.parse(result, &response) &&
          response.result().isObject())
      {
         const json::Object& licenseLimits = response.result().getObject();

         int maxUsers = 0, maxSessions = 0, currentUsers = 0, currentSessions = 0;
         error = json::readObject(licenseLimits,
                                  "maxUsers", maxUsers,
                                  "maxSessions", maxSessions,
                                  "currentUsers", currentUsers,
                                  "currentSessions", currentSessions);
         if (!error)
         {
            json::Object responseObj;
            responseObj["maxUsers"] = maxUsers;
            responseObj["maxSessions"] = maxSessions;
            responseObj["currentUsers"] = currentUsers;
            responseObj["currentSessions"] = currentSessions;

            // do not refresh credentials since graphs are updated automatically
            pConnection->response().addHeader(kRStudioRpcRefreshAuthCreds, "0");

            pConnection->response().setContentType("application/json");
            pConnection->response().setBody(responseObj.write());
            pConnection->writeResponse();
         }
         else
         {
            pConnection->writeError(error);
            LOG_ERROR(error);
         }
      }
      else
      {
         pConnection->writeError(Error(json::errc::ParseError, ERROR_LOCATION));
         LOG_ERROR_MESSAGE("user-licensing-limits RPC returned invalid object: " + result.write());
      }
   }
   else
   {
      pConnection->writeError(error);
      LOG_ERROR(error);
   }
}

} // namespace utils
} // namespace admin
} // namespace rstudio



