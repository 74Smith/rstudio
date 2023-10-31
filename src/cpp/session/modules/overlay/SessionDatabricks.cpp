/*
 * SessionDatabricks.cpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

#include "SessionDatabricks.hpp"
#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionModuleContext.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/json/Json.hpp>

#include <core/Exec.hpp>
#include <core/json/JsonRpc.hpp>

#include <r/RExec.hpp>
#include <r/RSexp.hpp>
#include <r/RJson.hpp>

#include "session-config.h"

using namespace rstudio::core;
namespace rstudio {
namespace session {
namespace modules {
namespace databricks {

bool s_databricksEnabled = false;

void onSessionInfo(json::Object* pSessionInfo)
{
   json::Object& sessionInfo = *pSessionInfo;
   sessionInfo["databricks_enabled"] = s_databricksEnabled;
}

core::Error databricksGetRpc(const core::json::JsonRpcRequest& request, core::json::JsonRpcResponse* pResponse)
{
   core::json::Object jsonResult;
   std::string apiPath, apiType, params;
   core::Error error = core::json::readParams(
            request.params,
            &apiPath,
            &apiType,
            &params
   );
   if (error)
   {
      return error;
   }

   // Identify to Databricks that requests are coming from Workbench.
   // Set the user agent env var if it is not already set.
   if (system::getenv("SPARK_CONNECT_USER_AGENT").empty())
   {
      system::setenv("SPARK_CONNECT_USER_AGENT", "posit-workbench-rstudio/" RSTUDIO_VERSION);
   }

   SEXP result;
   r::sexp::Protect protect;
   error = r::exec::RFunction(".rs.performDatabricksRequest")
            .addParam(apiPath)
            .addParam(apiType)
            .addParam(params)
            .call(&result, &protect);
   std::string databricksResult = r::sexp::asString(result);
   LOG_DEBUG_MESSAGE(databricksResult);
   jsonResult["response"] = databricksResult;
   pResponse->setResult(jsonResult);
   return core::Success();
}

bool databricksEnabled()
{
   return s_databricksEnabled;
}

core::Error initialize()
{
   s_databricksEnabled = session::options().getBoolOverlayOption(kDatabricksEnabled);

   using namespace module_context;
   events().onSessionInfo.connect(onSessionInfo);

   // register rpc functions
   core::ExecBlock initBlock;
   initBlock.addFunctions()
     (boost::bind(module_context::registerRpcMethod, "databricks_request", databricksGetRpc))
     (boost::bind(module_context::sourceModuleRFile, "SessionDatabricks.R"))
   ;
   return initBlock.execute();
}

} // namespace databricks
} // namespace modules
} // namespace session
} // namespace rstudio