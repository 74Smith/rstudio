/*
 * SessionServerRpcOverlay.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include <core/SocketRpc.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/json/Json.hpp>

#include <core/SocketRpc.hpp>
#include <core/http/URL.hpp>

#include <session/SessionOptionsOverlay.hpp>

#include <boost/asio/io_service.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace server_rpc {
namespace overlay {

bool useHttp()
{
   return options().getOverlayOption(kRServerAddress).empty();
}

Error invokeServerRpc(
   const std::string& endpoint,
   const json::Object& request,
   json::Value* pResult)
{
   std::string serverAddress = options().getOverlayOption(kRServerAddress);

   http::URL url(serverAddress);
   int timeout = safe_convert::stringTo<int>(
         options().getOverlayOption(kRServerConnectionTimeout), 10);
   
   if (!url.isValid())
   {
      // not a valid url - we assume this is just a hostname or IP address
      std::string tcpPort = options().getOverlayOption(kRServerTcpPort);
      LOG_DEBUG_MESSAGE("Invoking rserver RPC '" + endpoint + "' on host " + 
            serverAddress + ":" + tcpPort);
      return socket_rpc::invokeRpc(
            serverAddress, 
            tcpPort, 
            false, // no SSL 
            false, // no cert verification
            boost::posix_time::seconds(timeout), 
            endpoint, 
            request, 
            pResult);
   }
   else
   {
      // valid url - combine url path with requested endpoint
      bool verifySslCerts = options().getOverlayOption(kRServerVerifySslCerts) == "1";
      LOG_DEBUG_MESSAGE("Invoking rserver RPC '" + endpoint + "' on URL " + 
            serverAddress +
            (verifySslCerts ? "" : " without SSL validation"));
      return socket_rpc::invokeRpc(
            url.hostname(), 
            url.portStr(), 
            url.protocol() == "https", // SSL flag
            verifySslCerts, // skip SSL verification if requested
            boost::posix_time::seconds(timeout), 
            url.path() + endpoint, 
            request, 
            pResult);
   }

   return Success();
}

void invokeServerRpcAsync(
   boost::asio::io_service& ioService,
   const std::string& endpoint,
   const json::Object& request,
   const socket_rpc::RpcResultHandler& onResult,
   const socket_rpc::RpcErrorHandler& onError)
{
   std::string serverAddress = options().getOverlayOption(kRServerAddress);

   http::URL url(serverAddress);
   int timeout = safe_convert::stringTo<int>(
         options().getOverlayOption(kRServerConnectionTimeout), 10);

   if (!url.isValid())
   {
      // not a valid url - we assume this is just a hostname or IP address
      std::string tcpPort = options().getOverlayOption(kRServerTcpPort);
      LOG_DEBUG_MESSAGE("Invoking async rserver RPC '" + endpoint + "' on host " + 
            serverAddress + ":" + tcpPort);
      return socket_rpc::invokeRpcAsync(ioService,
                                        serverAddress,
                                        tcpPort,
                                        false, // no SSL
                                        false, // no cert verification
                                        boost::posix_time::seconds(timeout),
                                        endpoint,
                                        request,
                                        onResult,
                                        onError);
   }
   else
   {
      // valid url - combine url path with requested endpoint
      bool verifySslCerts = options().getOverlayOption(kRServerVerifySslCerts) == "1";
      LOG_DEBUG_MESSAGE("Invoking async rserver RPC '" + endpoint + "' on URL " + 
            serverAddress +
            (verifySslCerts ? "" : " without SSL validation"));
      return socket_rpc::invokeRpcAsync(ioService,
                                        url.hostname(),
                                        url.portStr(),
                                        url.protocol() == "https",
                                        verifySslCerts,
                                        boost::posix_time::seconds(timeout),
                                        url.path() + endpoint,
                                        request,
                                        onResult,
                                        onError);
   }
}

} // namespace overlay
} // namespace server_rpc
} // namespace session
} // namespace rstudio
