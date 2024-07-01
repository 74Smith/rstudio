/*
 * SessionPidToContext.hpp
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

// Everything is defined inine here so we can share code between
// rserver and rserver-admin without linking

#ifndef SERVER_CORE_SESSION_PID_TO_CONTEXT_HPP
#define SERVER_CORE_SESSION_PID_TO_CONTEXT_HPP

#include <string>

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/Log.hpp>
#include <core/FileSerializer.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/SocketRpc.hpp>
#include <core/r_util/RSessionContext.hpp>

#include <core/system/Environment.hpp>

#include <server_core/sessions/SessionLocalStreams.hpp>

#define kServerLocalSocketPathEnvVar "RS_SERVER_LOCAL_SOCKET_PATH"
#define kSessionTmpDirEnvVar         "RS_SESSION_TMP_DIR"

using namespace boost::placeholders;

namespace rstudio {
namespace server_core {
namespace sessions {

inline std::string readPidStr(const core::FilePath& pidFilePath)
{
   using namespace rstudio::core;

   std::string pid;
   Error error = core::readStringFromFile(pidFilePath, &pid);
   if (error)
      LOG_ERROR(error);

   return boost::algorithm::trim_copy(pid);
}

inline pid_t readPid(const core::FilePath& pidFilePath)
{
   std::string pidStr = readPidStr(pidFilePath);
   pid_t pid = core::safe_convert::stringTo<pid_t>(pidStr, -1);
   return pid;
}

inline bool findPidFile(int level,
                        const core::FilePath& file,
                        const std::string& fileToFind,
                        boost::shared_ptr<core::FilePath> *pPath)
{
   if (file.getFilename() == fileToFind)
   {
      (*pPath).reset(new core::FilePath(file.getAbsolutePath()));
      return false;
   }

   return true;
}

inline pid_t findSessionPid(const std::string& sessionId,
                            const std::string& username)
{
   boost::shared_ptr<core::FilePath> filePath;

   core::FilePath sessionTmpDir(core::system::getenv(kSessionTmpDirEnvVar));
   core::FilePath pidDir = sessionTmpDir.completeChildPath(username + "-ds");
   if (pidDir.exists())
   {
      pidDir.getChildrenRecursive(boost::bind(findPidFile,
                                  _1,
                                  _2,
                                  sessionId + ".pid",
                                  &filePath));

      if (filePath)
      {
         pid_t pid = readPid(*filePath);
         return pid;
      }
   }

   return -1;
}

inline pid_t readSingleSessionPid(const std::string& username)
{
   core::FilePath sessionTmpDir(core::system::getenv(kSessionTmpDirEnvVar));
   core::FilePath pidFile = sessionTmpDir.completeChildPath(username + "-d.pid");
   if (pidFile.exists())
   {
      pid_t pid = readPid(pidFile);
      return pid;
   }

   return -1;
}

inline bool streamForPidIterator(const core::FilePath& filePath,
                                 const std::string& pid,
                                 core::FilePath* pStreamFile)
{
   using namespace rstudio::core;

   if (!filePath.isDirectory() && filePath.getExtensionLowerCase() == ".pid")
   {
      if (readPidStr(filePath) == pid)
      {
         *pStreamFile = filePath.getParent().completeChildPath(filePath.getStem());
         return false; // halt ieration
      }
      else
      {
         return true; // continue iteration
      }
   }
   else
   {
      return true; // continue iteration
   }
}

inline core::r_util::SessionContext sessionContextForPid(
                                       const std::string& username,
                                       const std::string& pid)
{
   using namespace rstudio::core;

   // first check for a single pid path (when not running multi-session)
   FilePath userStreamPidPath = local_streams::streamPath(
                          r_util::sessionScopePrefix(username) + ".pid");
   if (userStreamPidPath.exists())
   {
      if (readPidStr(userStreamPidPath) == pid)
         return r_util::SessionContext(username);
      else
         return r_util::SessionContext();
   }
   // now scan the entire scopes directory for pid files
   else
   {
      FilePath sessionsDir = local_streams::streamPath(
                                    r_util::sessionScopesPrefix(username));

      FilePath streamPath;
      Error error = sessionsDir.getChildrenRecursive(
             boost::bind(streamForPidIterator, _2, pid, &streamPath));
      if (!streamPath.isEmpty())
      {
         r_util::SessionScope scope = r_util::SessionScope::fromProjectId(
                                                streamPath.getParent().getFilename(),
                                                streamPath.getFilename());
         return r_util::SessionContext(username, scope);
      }
      else
      {
         if (error)
            LOG_ERROR(error);
         return r_util::SessionContext();
      }
   }
}


inline core::FilePath streamPathForPid(const std::string& username,
                                       const std::string& pid)
{
   using namespace rstudio::core;

   r_util::SessionContext context = sessionContextForPid(username, pid);
   if (!context.empty())
   {
      std::string streamFile = r_util::sessionContextFile(context);
      return local_streams::streamPath(streamFile);
   }
   else
   {
      return FilePath();
   }
}

inline void sendMethodToSession(
   const core::FilePath& streamPath,
   const std::string& baseUri,
   boost::asio::io_service& ioService,
   const std::string& method,
   const core::json::Value& params,
   core::http::ResponseHandler responseHandler,
   core::http::ErrorHandler errorHandler,
   core::http::ChunkHandler chunkHandler,
   const std::string& rpcSecret = std::string(),
   const core::http::ConnectionRetryProfile& connectionRetryProfile = core::http::ConnectionRetryProfile())
{
   // build rpc call
   core::json::Object rpcJson;
   rpcJson["method"] = method;

   // deduce parameter format based on json type
   if (params.isArray())
      rpcJson["params"] = params;
   else if (params.isObject())
      rpcJson["kwparams"] = params;

   // send http request asynchronously to the session
   boost::shared_ptr<core::http::LocalStreamAsyncClient> pClient(
    new core::http::LocalStreamAsyncClient(ioService, streamPath));
   core::http::Request& sessionRequest = pClient->request();
   sessionRequest.setMethod("POST");
   sessionRequest.setUri(baseUri + method);
   sessionRequest.setHeader("Accept", "application/json");

   if (!connectionRetryProfile.empty())
      pClient->setConnectionRetryProfile(connectionRetryProfile);

   // wrap the chunk handler in a function that will allow the caller to close the connection
   auto onChunk = [=](const core::http::Response& onResponse, const std::string& chunk)
   {
      bool keepStreaming = chunkHandler(onResponse, chunk);
      if (!keepStreaming)
      {
         pClient->close();
      }
      return keepStreaming;
   };

   if (chunkHandler.empty())
   {
      // there's no handler for individual chunks so close the connection once we're done
      sessionRequest.setHeader("Connection", "close");
   }
   else
   {
      // we have a chunk handler, keep the connection alive for chunked encoding
      sessionRequest.setHeader("Connection", "keep-alive");
   }

   if (!rpcSecret.empty())
      sessionRequest.setHeader(kServerRpcSecretHeader, rpcSecret);

   sessionRequest.setContentType("application/json");
   sessionRequest.setBody(rpcJson.write());

   pClient->execute(responseHandler, errorHandler, onChunk);
}

inline void sendMethodToLocalServer(
   boost::asio::io_service& ioService,
   const std::string& method,
   const core::json::Value& params,
   const std::string& rpcSecret,
   core::http::ResponseHandler responseHandler,
   core::http::ErrorHandler errorHandler,
   core::http::ChunkHandler chunkHandler = core::http::ChunkHandler())
{
   // note: requieres RPC secret because any user
   // can connect to rserver socket

   // get the stream path for rserver
   core::FilePath streamPath(core::system::getenv(kServerLocalSocketPathEnvVar));

   std::string url = "/";
   sendMethodToSession(streamPath, url, ioService, method, params,
                       responseHandler, errorHandler, chunkHandler, rpcSecret);
}

inline void sendMethodToSession(
   boost::asio::io_service& ioService,
   const std::string& username,
   const std::string& method,
   const core::json::Value& params,
   pid_t pid,
   core::http::ResponseHandler responseHandler,
   core::http::ErrorHandler errorHandler,
   core::http::ChunkHandler chunkHandler = core::http::ChunkHandler())
{
   // get the session's stream path
   std::string pidStr = core::safe_convert::numberToString<pid_t>(pid);
   core::FilePath streamPath = streamPathForPid(username, pidStr);
   if (streamPath.isEmpty())
   {
      return;
   }

   sendMethodToSession(streamPath, "/rpc/", ioService, method, params,
                       responseHandler, errorHandler, chunkHandler);
}

inline void sendMethodToLauncherSession(
   boost::asio::io_service& ioService,
   const std::string& sessionId,
   const std::string& username,
   const std::string& method,
   const core::json::Value& params,
   const std::string& rpcSecret,
   core::http::ResponseHandler responseHandler,
   core::http::ErrorHandler errorHandler,
   core::http::ChunkHandler chunkHandler = core::http::ChunkHandler())
{
   // get the stream path for rserver
   // all job launcher rpcs are routed through the server process
   // so that the proper request signing can be done
   //
   // note: we use the local socket here instead of the rpc socket
   // because in job launcher mode, the rpc socket does not exist
   // this is because sessions must connect back via TCP since
   // sessions exist on different nodes than the server process
   // and nginx proxies http requests to the main socket
   core::FilePath streamPath(core::system::getenv(kServerLocalSocketPathEnvVar));

   std::string url = "/job_launcher_session_rpc/" + username + "/" + sessionId + "/";
   sendMethodToSession(streamPath, url, ioService, method, params,
                       responseHandler, errorHandler, chunkHandler, rpcSecret);
}

} // namespace sessions
} // namespace server_core
} // namespace rstudio

#endif /* SERVER_CORE_SESSION_PID_TO_CONTEXT_HPP */
