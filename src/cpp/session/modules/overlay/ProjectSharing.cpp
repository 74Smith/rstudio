/*
 * ProjectSharing.cpp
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
#include <core/Exec.hpp>
#include <core/FileSerializer.hpp>

#include <session/SessionModuleContext.hpp>
#include <session/projects/SessionProjects.hpp>

#include "ProjectSharing.hpp"

#define SHARING_SETTINGS_FILE "project-sharing.users"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace project_sharing {

namespace {

FilePath sharedUsersPath()
{
   return projects::projectContext().scratchPath().complete(
            SHARING_SETTINGS_FILE);
}

Error loadSharedUsers(std::vector<std::string> *pUsers)
{
   return core::readStringVectorFromFile(sharedUsersPath(),
            pUsers);
}

Error saveSharedUsers(std::vector<std::string>& users)
{
   return core::writeStringVectorToFile(sharedUsersPath(),
             users);
}

Error getSharedUsers(const json::JsonRpcRequest& request,
                     json::JsonRpcResponse* pResponse)
{
   // if we don't have a record of shared users, just return an empty list
   if (!sharedUsersPath().exists())
   {
      pResponse->setResult(json::Array());
      return Success();
   }

   std::vector<std::string> sharedUsers;

   Error error = loadSharedUsers(&sharedUsers);
   if (error)
      return error;

   pResponse->setResult(json::toJsonArray(sharedUsers));

   return Success();
}

Error setSharedUsers(const json::JsonRpcRequest& request,
                     json::JsonRpcResponse* pResponse)
{
   json::Array sharedUsers;
   Error error = json::readParams(request.params, &sharedUsers);
   if (error)
      return error;

   std::vector<std::string> users;
   if (json::fillVectorString(sharedUsers, &users))
   {
      error = saveSharedUsers(users);
      if (error)
         return error;
   }

   return Success();
}
}

Error initialize()
{
   using namespace session::module_context;

   // this module is not useful outside a project
   if (!projects::projectContext().hasProject())
      return Success();

   ExecBlock initBlock ;
   initBlock.addFunctions()
      (bind(registerRpcMethod, "get_shared_users", getSharedUsers))
      (bind(registerRpcMethod, "set_shared_users", setSharedUsers));

   return initBlock.execute();
   return Success();
}

} // namespace project_sharing
} // namespace modules
} // namespace session
} // namespace rstudio
