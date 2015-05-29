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
#include <core/Log.hpp>
#include <core/FileSerializer.hpp>

#include <core/r_util/RSessionContext.hpp>

#include <session/SessionLocalStreams.hpp>


namespace rstudio {
namespace session {

namespace {

std::string readPid(const core::FilePath& pidFilePath)
{
   using namespace rstudio::core;

   std::string pid;
   Error error = core::readStringFromFile(pidFilePath, &pid);
   if (error)
      LOG_ERROR(error);

   return boost::algorithm::trim_copy(pid);
}

bool streamForPidIterator(const core::FilePath& filePath,
                          const std::string& pid,
                          core::FilePath* pStreamFile)
{
   using namespace rstudio::core;

   if (!filePath.isDirectory() && filePath.extensionLowerCase() == ".pid")
   {
      if (readPid(filePath) == pid)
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

} // anonymous namespace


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
      if (readPid(userStreamPidPath) == pid)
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


} // namespace session
} // namespace rstudio

#endif /* SESSION_PID_TO_CONTEXT_HPP */
