/*
 * ProjectUsers.cpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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

#include <core/Error.hpp>
#include <core/FileLock.hpp>
#include <core/json/Json.hpp>
#include <core/FileSerializer.hpp>
#include <core/Exec.hpp>

#include <session/SessionOptions.hpp>
#include <session/SessionModuleContext.hpp>

#include <fstream>

#include "ProjectUsers.hpp"

#define kUserExt ".user"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace project_users {

namespace {

// the file that represents our own user data
FilePath s_userFile;
FileLock s_userFileLock;

FilePath projectUserDir()
{
   return module_context::sharedScratchPath().complete("users");
}

Error initializeUserFile()
{
   // ensure we have a directory to host the user file
   Error error = projectUserDir().ensureDirectory();
   if (error)
      return error;

   // create the filename representing our session
   std::string sessionId = options().sessionScope().id();
   s_userFile = projectUserDir().complete(sessionId + kUserExt);


   // create a JSON object reprsenting our own user information
   json::Object user;
   user["username"] = options().userIdentity();
   user["session_id"] = sessionId;
   user["color"] = "#ff0000";

   // write the file
   std::ofstream userFile(s_userFile.absolutePath().c_str(), std::ios::out);
   json::write(user, userFile);
   userFile.close();

   // acquire a lock on it, so other user sessions will know it's connected
   // to a live session
   error = s_userFileLock.acquire(s_userFile);
   if (error)
   {
      // if we can't acquire a lock, we shouldn't fail startup--this just means
      // that other sessions won't know ours is live
      LOG_ERROR(error);
   }

   return Success();
}

void onShutdown(bool)
{
   if (s_userFile.exists())
   {
      // if our user file is locked, release it
      if (FileLock::isLocked(s_userFile))
         s_userFileLock.release();

      // remove our user file
      Error error = s_userFile.remove();
      if (error)
      {
         LOG_ERROR(error);
      }
   }
}

} // anonymous namespace

Error initialize()
{
   using namespace rstudio::core;
   using namespace session::module_context;

   module_context::events().onShutdown.connect(onShutdown);

   ExecBlock initBlock;
   initBlock.addFunctions()
      (initializeUserFile)
   ;

   return initBlock.execute();
}


} // namespace project_users
} // namespace modules
} // namespace session
} // namespace rstudio
