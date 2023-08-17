/*
 * RpcSend.cpp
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

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>

#include <core/system/PosixChildProcess.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/json/JsonRpc.hpp>

using namespace rstudio::core;

namespace rstudio
{
namespace server_core
{

Error runRpcSend(const FilePath& executablePath,
                 const std::string& rpcEndpoint,
                 json::JsonRpcResponse* pResponse,
                 const json::Array& params)
{
   // find the rpcsend binary - depending on whether this is a local dev run or
   // an installation run, the path may vary
   FilePath rpcSendPath =
       executablePath.getParent().completeChildPath("rpcsend");
   if (!rpcSendPath.exists())
   {
      rpcSendPath = executablePath.getParent().getParent().completeChildPath(
          "rpcsend/rpcsend");
      if (!rpcSendPath.exists())
      {
         return systemError(boost::system::errc::no_such_file_or_directory,
                            "Could not located rpcsend binary",
                            ERROR_LOCATION);
      }
   }

   std::vector<std::string> args;
   args.push_back(rpcEndpoint);
   args.push_back(params.write());

   core::system::ProcessOptions options;
   options.threadSafe = true;
   core::system::SyncChildProcess child(
       rpcSendPath.getAbsolutePath(), args, options);

   core::system::ProcessResult result;
   Error error = child.run(std::string(), &result);
   if (error)
      return error;

   std::string output;
   if (result.stdOut.empty() && !result.stdErr.empty())
      output = result.stdErr;
   else
      output = result.stdOut;

   if (!json::JsonRpcResponse::parse(output, pResponse))
   {
      return systemError(boost::system::errc::protocol_error,
                         "Call to " + rpcEndpoint +
                             " returned invalid response: " + output,
                         ERROR_LOCATION);
   }

   return Success();
}

// safely converts an unhappy rpcResponse to an Error object,
// we also enrich the error message with as much metadata as
// we can find.
Error rpcResponseToError(json::JsonRpcResponse response, const std::string& message)
{
   if (response.error().isObject())
   {
      json::Object object = response.error().getObject();
      json::Object errorObject;
      if (object["error"].isObject())
      {
         errorObject = object["error"].getObject();
      }

      int errorCode;
      if (errorObject["code"].isInt())
      {
         errorCode = errorObject["code"].getInt();
      }
      else
      {
         errorCode = boost::system::errc::operation_canceled;
      }
      std::string errorMsg = message;
      if (errorObject["message"].isString())
      {
         errorMsg = errorMsg + ": " + errorObject["message"].getString();
      }
      if (object["properties"].isObject())
      {
         json::Object properties = object["properties"].getObject();
         if (properties["description"].isString())
         {
            errorMsg = errorMsg + ": " + properties["description"].getString();
         }
      }
      if (errorObject["location"].isString())
      {
         errorMsg = errorMsg + " AT " + errorObject["location"].getString();
      }
      return systemError(
         errorCode,
         errorMsg,
         ERROR_LOCATION
      );
   }
   return Success();
}

}
}
