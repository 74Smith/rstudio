/*
 * RpcSendMain.cpp
 *
 * Copyright (C) 2009-20 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <unistd.h>

#include <iostream>

#include <shared_core/Error.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/Log.hpp>
#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>

#include <core/system/Environment.hpp>
#include <core/system/System.hpp>
#include <core/system/Xdg.hpp>

#include <server_core/SecureKeyFile.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>

#include <server/ServerConstants.hpp>

using namespace rstudio::core;
using namespace rstudio::server_core;

bool loadServerOptions(char * const argv[])
{
   using namespace boost::program_options;

   // we need to parse the server options to find out where the local server socket is located
   std::string dataDir;
   options_description server("server") ;
   server.add_options()
      ("server-data-dir",
       value<std::string>(&dataDir)->default_value("/var/run/rstudio-server"),
       "path to data directory where rstudio server will write run-time state");

   program_options::OptionsDescription serverDesc("rpcsend",
         rstudio::core::system::xdg::systemConfigFile("rserver.conf").getAbsolutePath());
   serverDesc.configFile.add(server);

   // read server options
   std::vector<std::string> unrecognized;
   ProgramStatus status =
         program_options::read(serverDesc,
                               1, //simulate there being no arguments (only program name is passed)
                               argv,
                               &unrecognized,
                               true); // allow parsing of unrecognized options within the config file

   if (status.exit())
      return false;

   // export necessary environment variable
   FilePath serverTmpDir = FilePath(dataDir).completeChildPath(kServerTmpDir);
   FilePath localSocketPath = serverTmpDir.completeChildPath(kServerLocalSocket);
   system::setenv(kServerLocalSocketPathEnvVar, localSocketPath.getAbsolutePath());

   return true;
}

int main(int argc, char * const argv[]) 
{
   rstudio::core::log::setProgramId("rpcsend");
   rstudio::core::system::initializeStderrLog("rpcsend", rstudio::core::log::LogLevel::WARN);

   if (argc != 3)
   {
      LOG_ERROR_MESSAGE("Usage: rpcsend [rpc method] [rpc json params]");
      return EXIT_FAILURE;
   }

   std::string rpcMethod = argv[1];
   std::string params = argv[2];

   json::Value paramsValue;
   if (paramsValue.parse(params))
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

   bool optionsParsed = loadServerOptions(argv);
   if (!optionsParsed)
   {
      LOG_ERROR_MESSAGE("Could not parse options from " +
                        rstudio::core::system::xdg::systemConfigFile("rserver.conf").getAbsolutePath());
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

