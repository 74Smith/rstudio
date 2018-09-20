/*
 * RpcSendMain.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
 *
 */

#include <unistd.h>

#include <iostream>

#include <core/Error.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/Log.hpp>
#include <core/system/System.hpp>

#include <server_core/SecureKeyFile.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>

using namespace rstudio::core;
using namespace rstudio::server_core;

int main(int argc, char * const argv[]) 
{
   initializeStderrLog("rpcsend", rstudio::core::system::kLogLevelWarning);

   if (argc != 3)
   {
      LOG_ERROR_MESSAGE("Usage: rpcsend [rpc method] [rpc json params]");
      return EXIT_FAILURE;
   }

   std::string rpcMethod = argv[1];
   std::string params = argv[2];

   json::Value paramsValue;
   if (!json::parse(params, &paramsValue))
   {
      LOG_ERROR_MESSAGE("Invalid json params");
      return EXIT_FAILURE;
   }

   std::string secret;
   Error error = key_file::readSecureKeyFile("session-rpc-key", &secret);
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   boost::asio::io_service ioService;
   bool errorOccurred = false;

   auto onResponse = [&](const http::Response& response)
   {
      json::JsonRpcResponse rpcResponse;

      if (!json::JsonRpcResponse::parse(response.body(), &rpcResponse))
      {
         errorOccurred = true;
         LOG_ERROR_MESSAGE("Invalid response returned from server: " +
                           response.statusMessage() +
                           " " +
                           response.body());
         return;
      }

      std::stringstream result;
      rpcResponse.write(result);
      std::cout << "Result: " << result.str() << std::endl;
   };

   auto onError = [&](const Error& error)
   {
      errorOccurred = true;
      LOG_ERROR(error);
   };

   sessions::sendMethodToLocalServer(ioService, rpcMethod, paramsValue, secret, onResponse, onError);
   ioService.run();

   return errorOccurred ? EXIT_FAILURE : EXIT_SUCCESS;
}

