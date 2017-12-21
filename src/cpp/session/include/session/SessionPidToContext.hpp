/*
 * SessionPidToContext.hpp
 *
 * Copyright (C) 2009-2015 by RStudio, Inc.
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

#ifndef SESSION_PID_TO_CONTEXT_HPP
#define SESSION_PID_TO_CONTEXT_HPP

#include <string>

#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/Log.hpp>
#include <core/FileSerializer.hpp>
#include <core/SafeConvert.hpp>
#include <core/r_util/RSessionContext.hpp>

#include <session/SessionLocalStreams.hpp>

#define kSessionTmpDir "/tmp/rstudio-rsession"

namespace rstudio {
namespace session {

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
   if (file.filename() == fileToFind)
   {
      (*pPath).reset(new core::FilePath(file.absolutePath()));
      return false;
   }

   return true;
}

inline pid_t findSessionPid(const std::string& sessionId,
                            const std::string& username)
{
   boost::shared_ptr<core::FilePath> filePath;

   core::FilePath pidDir(std::string(kSessionTmpDir) + "/" + username + "-ds");
   if (pidDir.exists())
   {
      pidDir.childrenRecursive(boost::bind(findPidFile,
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
   core::FilePath pidFile(std::string(kSessionTmpDir) + "/" + username + "-d.pid");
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

   if (!filePath.isDirectory() && filePath.extensionLowerCase() == ".pid")
   {
      if (readPidStr(filePath) == pid)
      {
         *pStreamFile = filePath.parent().childPath(filePath.stem());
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
   FilePath userStreamPidPath = session::local_streams::streamPath(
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
      FilePath sessionsDir = session::local_streams::streamPath(
                                    r_util::sessionScopesPrefix(username));

      FilePath streamPath;
      Error error = sessionsDir.childrenRecursive(
             boost::bind(streamForPidIterator, _2, pid, &streamPath));
      if (!streamPath.empty())
      {
         r_util::SessionScope scope = r_util::SessionScope::fromProjectId(
                                                streamPath.parent().filename(),
                                                streamPath.filename());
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
      return session::local_streams::streamPath(streamFile);
   }
   else
   {
      return FilePath();
   }
}

inline void sendMethodToSession(
   boost::shared_ptr<core::http::AsyncConnection> pConnection,
   const std::string& username,
   const std::string& method,
   const core::json::Array& params,
   pid_t pid,
   core::http::ResponseHandler responseHandler,
   core::http::ErrorHandler errorHandler)
{
   // build rpc call
   core::json::Object rpcJson;
   rpcJson["method"] = method;
   rpcJson["params"] = params;
   std::ostringstream ostr;
   core::json::write(rpcJson, ostr);

   // get the stream path
   std::string pidStr = core::safe_convert::numberToString<pid_t>(pid);
   core::FilePath streamPath = streamPathForPid(username, pidStr);
   if (streamPath.empty())
   {
      return;
   }

   // send http request asynchronously to the session
   boost::shared_ptr<core::http::LocalStreamAsyncClient> pClient(
    new core::http::LocalStreamAsyncClient(pConnection->ioService(), streamPath));
   core::http::Request& sessionRequest = pClient->request();
   sessionRequest.setMethod("POST");
   sessionRequest.setUri("/rpc/" + method);
   sessionRequest.setHeader("Accept", "application/json");
   sessionRequest.setHeader("Connection", "close");
   sessionRequest.setContentType("application/json");
   sessionRequest.setBody(ostr.str());

   pClient->execute(responseHandler, errorHandler);
}


} // namespace session
} // namespace rstudio

#endif /* SESSION_PID_TO_CONTEXT_HPP */
