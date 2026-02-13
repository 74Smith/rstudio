/*
 * SessionServerRpcOverlay.cpp
 *
 * Copyright (C) 2022 by Posit Software, PBC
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
#include <shared_core/json/Json.hpp>

#include <core/SocketRpc.hpp>
#include <core/http/URL.hpp>
#include <core/FileSerializer.hpp>
#include <core/system/Environment.hpp>

#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionModuleContext.hpp>
#include <session/SessionServerRpc.hpp>

#include <boost/asio/io_context.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace server_rpc {
namespace overlay {

namespace {

FilePath s_rpcCookieFilePath;             // Path on the file system where we store each successive rpc cookie

std::mutex s_token_mutex;    // mutex for refreshToken and rpcCookie*
std::string s_refreshToken;  // The current refresh token - used to get the next rpcCookie
std::string s_rpcCookie;     // The current rpc cookie
boost::posix_time::ptime s_rpcCookieExpiry; // Expire time of the current cookie

bool s_useRefreshToken = false;

const int kInvalidTokenRefreshSecs = 20; // Number of seconds to wait for trying to refresh when there's an invalid token
const int kRefreshWindowSeconds = 60*5;  // Start refreshing before the rpc cookie expires
const std::string kRefreshTokenMethod = "rpc_refresh";  // Start refreshing before the rpc cookie expires

void setRefreshToken(const std::string& newToken)
{
   std::lock_guard<std::mutex> guard(s_token_mutex);
   s_refreshToken = newToken;
}

std::string getRefreshToken()
{
   std::lock_guard<std::mutex> guard(s_token_mutex);
   return s_refreshToken;
}

void setRpcCookie(const std::string& newCookie, boost::posix_time::ptime expiry)
{
   {
      std::lock_guard<std::mutex> guard(s_token_mutex);
      s_rpcCookie = newCookie;
      s_rpcCookieExpiry = expiry;
   }
#ifndef _WIN32
   if (!s_rpcCookieFilePath.exists())
   {
      // We don't have a utility to create a file and change it's mode so create it with a dummy cookie,
      // change it's mode then update it.
      core::writeStringToFile(s_rpcCookieFilePath, "***");
      s_rpcCookieFilePath.changeFileMode(FileMode::USER_READ_WRITE);
   }
   else
      s_rpcCookieFilePath.changeFileMode(FileMode::USER_READ_WRITE);
   core::writeStringToFile(s_rpcCookieFilePath, newCookie);
#endif
}

std::string getRpcCookie()
{
   std::lock_guard<std::mutex> guard(s_token_mutex);
   return s_rpcCookie;
}

bool parseCookieExpiry(const std::string& cookie, boost::posix_time::ptime *pExpiry)
{
   boost::char_separator<char> separator("|");
   std::string expiresStr;

   boost::tokenizer<boost::char_separator<char> > cookieTokens(cookie, separator);
   auto cookieIter = cookieTokens.begin();
   if (cookieIter != cookieTokens.end())
      *cookieIter++; // skip value
   if (cookieIter != cookieTokens.end())
   {
      expiresStr = http::util::urlDecode(*cookieIter++);
      *pExpiry = http::util::parseHttpDate(expiresStr);
      return *pExpiry != boost::posix_time::not_a_date_time;
   }
   return false;
}

// Updating the Rpc Cookie for the first time and after refresh token
boost::posix_time::time_duration updateRpcCookie(const std::string& newCookie, bool initialCookie)
{
   boost::posix_time::ptime expiry;
   if (!parseCookieExpiry(newCookie, &expiry))
   {
      LOG_ERROR_MESSAGE("Unable to parse expiration date from RPC cookie: " + newCookie);
      expiry = boost::posix_time::microsec_clock::universal_time();
   }

   int nextPollSecs = kInvalidTokenRefreshSecs;

   boost::posix_time::time_duration cookieDuration = expiry - boost::posix_time::second_clock::universal_time();
   setRpcCookie(newCookie, expiry);
   double expireTime = cookieDuration.total_seconds() / 60;
   nextPollSecs = cookieDuration.total_seconds() - kRefreshWindowSeconds;
   if (initialCookie)
      LOG_DEBUG_MESSAGE("Initial rpc cookie - expiring in: " + core::string_utils::formatDouble(expireTime, 1) + " minutes - will refresh token in: " + std::to_string((int)(nextPollSecs/60)) + " minutes");
   else
      LOG_DEBUG_MESSAGE("Updated rpc cookie - expiring in: " + core::string_utils::formatDouble(expireTime, 1) + " minutes - will refresh token in: " + std::to_string((int)(nextPollSecs/60)) + " minutes");

   return boost::posix_time::seconds(nextPollSecs);
}

void handleTokenError(Error error)
{
   // TODO: look at cookie expiration time, decide whether to flag this to the user or not
   LOG_ERROR(error);
}

// Called on a delayed timer to update the rpc cookie from the refresh token
void refreshRpcCookie()
{
   std::string method(kRefreshTokenMethod);
   json::JsonRpcRequest request;
   request.method = method;
   request.kwparams["refresh_token"] = getRefreshToken();

   server_rpc::invokeServerRpcAsync(
      "/rpc_refresh", request.toJsonObject(),
      [=](const json::Value& rpcResultVal)
      {
         boost::posix_time::time_duration nextRefreshTime;
         if (rpcResultVal.isObject())
         {
            json::Object rpcResult = rpcResultVal.getObject();

            if (rpcResult.hasMember("error"))
            {
               Error error = systemError(boost::system::errc::state_not_recoverable, "Failed to rotate token", ERROR_LOCATION);
               json::Value errorVal = rpcResult["error"];
               std::string errorMessage;
               if (errorVal.isObject())
               {
                  json::Object errorObj = errorVal.getObject();
                  if (errorObj.hasMember("message"))
                  {
                     json::Value val = errorObj["message"];
                     if (val.isString())
                        errorMessage = val.getString();
                  }
               }

               if (!errorMessage.empty())
                  error.addProperty("server-error", errorMessage);
               handleTokenError(error);
               nextRefreshTime = boost::posix_time::seconds(kInvalidTokenRefreshSecs);
            }
            else
            {
               std::string newCookie, newToken;
               Error error = json::readObject(rpcResult, "rpc_cookie", newCookie, "refresh_token", newToken);
               if (error)
               {
                  error.addProperty("detail", "Failed to rotate token: server returned invalid response");
                  handleTokenError(error);
                  nextRefreshTime = boost::posix_time::seconds(kInvalidTokenRefreshSecs);
               }
               else
               {
                  setRefreshToken(newToken);
                  nextRefreshTime = updateRpcCookie(newCookie, false);
               }
            }
         }
         else
         {
            handleTokenError(systemError(boost::system::errc::invalid_argument, "Unexpected response from refresh token api", ERROR_LOCATION));

            nextRefreshTime = boost::posix_time::seconds(kInvalidTokenRefreshSecs);
         }
         module_context::scheduleDelayedWork(nextRefreshTime, refreshRpcCookie);
      },
      [](const Error& e)
      {
         Error error = e;
         error.addProperty("description", "Failed to retrieve new RPC auth cookie. ");
         LOG_ERROR(error);

         // Try again after medium delay
         module_context::scheduleDelayedWork(boost::posix_time::seconds(kInvalidTokenRefreshSecs), refreshRpcCookie);
      });
}

}

// Callback used by SocketRpc and MonitorClient to set auth headers in the request
void serverRpcAuthHandler(core::http::Request* pRequest)
{
   // Using the current rpcCookie
   pRequest->setHeader(kRStudioRpcCookieHeader, getRpcCookie());
}

Error initialize()
{
   std::string tokenDirName = core::system::getenv("PWB_SESSION_RUNTIME_DIR");
   if (tokenDirName.empty())
   {
      s_useRefreshToken = false;
      return Success();
   }

   FilePath tokenDir(tokenDirName);
   if (!tokenDir.isDirectory())
   {
      s_useRefreshToken = false;
      return Success();
   }

   FilePath refreshTokenPath = tokenDir.completeChildPath("refresh");
   std::string initialToken;
   Error error = core::readStringFromFile(refreshTokenPath, &initialToken);
   if (error)
   {
      s_useRefreshToken = false;
      return Success();
   }

   setRefreshToken(initialToken);
   s_useRefreshToken = true;

   error = refreshTokenPath.remove();
   if (error)
   {
      error.addProperty("description", "Failed to remove refresh token with path: " + refreshTokenPath.getAbsolutePath());
      LOG_ERROR(error);
   }

   s_rpcCookieFilePath = tokenDir.completeChildPath("rpc_cookie");

   if (initialToken.empty())
      return systemError(boost::system::errc::no_such_file_or_directory,
                         "Invalid refresh token found in file: " + refreshTokenPath.getAbsolutePath(), ERROR_LOCATION);

   std::string initialCookie = core::system::getenv(kRstudioRpcCookieEnvVar);
   if (initialCookie.empty())
      return systemError(boost::system::errc::no_such_file_or_directory,
                         "Missing session rpc cookie: " kRstudioRpcCookieEnvVar, ERROR_LOCATION);

   boost::posix_time::time_duration nextPollTime = updateRpcCookie(initialCookie, true);

#ifndef _WIN32
   socket_rpc::setRpcAuthCallback(serverRpcAuthHandler);
#endif

   // Refresh the first cookie shortly after startup
   module_context::scheduleDelayedWork(nextPollTime, refreshRpcCookie);

   return Success();
}

bool useHttp()
{
   return !options().getOverlayOption(kRServerAddress).empty();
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
         core::http::URL::formatHostPort(serverAddress, tcpPort));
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
   boost::asio::io_context& ioContext,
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
         core::http::URL::formatHostPort(serverAddress, tcpPort));
      return socket_rpc::invokeRpcAsync(ioContext,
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
      return socket_rpc::invokeRpcAsync(ioContext,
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
