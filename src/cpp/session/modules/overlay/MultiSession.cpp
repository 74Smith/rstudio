/*
 * MultiSession.cpp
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

#include "MultiSession.hpp"

#include <boost/foreach.hpp>
#include <boost/bind/bind.hpp>
#include <boost/shared_ptr.hpp>

#include <shared_core/Error.hpp>
#include <core/Exec.hpp>

#include <core/system/Environment.hpp>

#include <core/r_util/RActiveSessions.hpp>

#include <r/RSexp.hpp>
#include <r/RRoutines.hpp>

#include <session/SessionActiveSessionsStorage.hpp>
#include <session/SessionScopes.hpp>
#include <session/SessionOptions.hpp>
#include <session/RVersionSettings.hpp>

#include <session/SessionModuleContext.hpp>
#include <session/SessionSourceDatabase.hpp>
#include <session/SessionWorkspaces.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace multi_session {

namespace {


Error getNewSessionUrl(const json::JsonRpcRequest& request,
                       json::JsonRpcResponse* pResponse)
{
   // read params
   bool isProject;
   std::string hostPageUrl, directory;
   json::Value rVersionJson;
   json::Value launchSpec;
   Error error = json::readParams(request.params,
                                  &hostPageUrl,
                                  &isProject,
                                  &directory,
                                  &rVersionJson,
                                  &launchSpec);
   if (error)
      return error;

   // allocate a new session
   // we set initial to false because this is not the "initial" session,
   // and the working directory override needs to be respected (instead of populating with user defaults)
   std::string id;
   error = module_context::activeSessions().create(
                                 isProject ? directory : kProjectNone,
                                 directory,
                                 launchSpec,
                                 false,
                                 kWorkbenchRStudio,
                                 &id);
   if (error)
      return error;

   // create the scope
   r_util::SessionScope scope;
   if (isProject)
   {
      scope = r_util::SessionScope::fromProject(
                    directory,
                    id,
                    filePathToProjectId(module_context::userScratchPath(),
                                        FilePath(options().getOverlayOption(
                                                 kSessionSharedStoragePath))));
   }
   else
   {
      scope = r_util::SessionScope::projectNone(id);
   }

   // check for a version specification
   if (json::isType<json::Object>(rVersionJson))
   {
      std::string version, rHome, label;
      Error error = json::readObject(rVersionJson.getObject(),
                                     "version", version,
                                     "r_home", rHome,
                                     "label", label);
      if (!error)
      {
         // get the session and set the version
         boost::shared_ptr<r_util::ActiveSession> pSession =
                                 module_context::activeSessions().get(id);
         pSession->setRVersion(version, rHome, label);

         // if we had a project directory as well then
         // set its version (this is necessary because
         // project versions override session versions)
         if (isProject)
         {
            RVersionSettings verSettings(
                                   options().userScratchPath(),
                                   FilePath(options().getOverlayOption(
                                               kSessionSharedStoragePath)));
            verSettings.setProjectLastRVersion(directory,
                                               module_context::sharedProjectScratchPath(),
                                               version,
                                               rHome,
                                               label);
         }
      }
      else
      {
         LOG_ERROR(error);
      }
   }

   // return the url for the scope
   pResponse->setResult(r_util::createSessionUrl(hostPageUrl, scope));
   return Success();
}

Error getActiveSessions(const json::JsonRpcRequest& request,
                        json::JsonRpcResponse* pResponse)
{
   // read params
   std::string hostPageUrl;
   Error error = json::readParams(request.params, &hostPageUrl);
   if (error)
      return error;

   system::User currUser;
   error = system::User::getCurrentUser(currUser);
   if (error)
      return error;

   // return sesssions
   pResponse->setResult(session::workspaces::getActiveSessions(
      options().sessionUseFileStorage(),
      currUser,
      module_context::userHomePath(),
      options().userScratchPath(),
      FilePath(options().getOverlayOption(
               kSessionSharedStoragePath)),
      options().projectSharingEnabled(),
      storage::getSessionRpcInvoker(),
      hostPageUrl,
      nullptr));
   return Success();
}

Error setSessionLabel(const json::JsonRpcRequest& request,
                      json::JsonRpcResponse* pResponse)
{

   std::string label;
   Error error = json::readParams(request.params, &label);
   if (error)
      return error;

   module_context::activeSession().setLabel(label);

   return Success();
}

Error deleteSessionDir(const json::JsonRpcRequest& request,
                       json::JsonRpcResponse* pResponse)
{
   std::string sessionId;
   Error error = json::readParams(request.params, &sessionId);
   if (error)
      return error;


   // Get the active sessions storage
   std::shared_ptr<r_util::IActiveSessionsStorage> storage;
   error = storage::activeSessionsStorage(&storage);
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   // delete sessions directory
   r_util::ActiveSessions sessions(storage, options().userScratchPath());
   boost::shared_ptr<r_util::ActiveSession> pSession = sessions.get(sessionId);

   error = pSession->destroy();
   if (error)
   {
      return error;
   }
   return Success();
}

Error updateSessionLaunchParams(const json::JsonRpcRequest& request,
                                json::JsonRpcResponse* pResponse)
{
   std::string sessionId;
   json::Object launchParams;
   Error error = json::readParams(request.params,
                                  &sessionId,
                                  &launchParams);
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   // Get the active sessions storage
   std::shared_ptr<r_util::IActiveSessionsStorage> storage;
   error = storage::activeSessionsStorage(&storage);
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   r_util::ActiveSessions sessions(storage, options().userScratchPath());
   sessions.get(sessionId)->setLaunchParameters(launchParams);

   return Success();
}

void onSessionActivity(boost::shared_ptr<bool> pHadInput)
{
   *pHadInput = true;
}


bool updateLastUsed(boost::shared_ptr<bool> pHadInput)
{
   if (*pHadInput)   
   {
      module_context::activeSession().setLastUsed();
      *pHadInput = false;
   }
   return true;
}

void onSessionCountChanged(size_t count)
{
   json::Object dataJson;
   dataJson["count"] = safe_convert::numberTo<int>(count, 1);
   ClientEvent event(client_events::kSessionCountChanged, dataJson);
   module_context::enqueClientEvent(event);
}

void onSessionInfo(json::Object* pSessionInfo)
{
   using namespace safe_convert;
   using namespace module_context;


   // Get the active sessions storage
   std::shared_ptr<r_util::IActiveSessionsStorage> storage;
   Error error = storage::activeSessionsStorage(&storage);
   if (error)
   {
      // Prevent a crash if we somehow fail to get a storage.
      LOG_ERROR(error);
      return;
   }

   r_util::ActiveSessions sessions(storage, userScratchPath());
   size_t count = sessions.list(userHomePath(),
                                options().projectSharingEnabled(), true).size();
   (*pSessionInfo)["active_session_count"] =  numberTo<int>(count, 1);

   if (session::options().showUserHomePage())
   {
      (*pSessionInfo)["user_home_page_url"]
            = session::workspaces::workspacesHomeUrlPath();
   }
}


} // anonymous namespace

Error initialize()
{ 
   // schedule callback to update active session last used
   boost::shared_ptr<bool> pHadInput(new bool(true));
   module_context::events().onConsoleInput.connect(boost::bind(onSessionActivity, pHadInput));
   source_database::events().onDocUpdated.connect(boost::bind(onSessionActivity, pHadInput));
   module_context::schedulePeriodicWork(boost::posix_time::minutes(1),
                                        boost::bind(updateLastUsed, pHadInput),
                                        false, // allow execution during idle
                                        true); // execute immediately

   // emit session count on client init
   module_context::events().onSessionInfo.connect(onSessionInfo);


   // Get the active sessions storage
   std::shared_ptr<r_util::IActiveSessionsStorage> storage;
   Error error = storage::activeSessionsStorage(&storage);
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   // track the active session count
   r_util::trackActiveSessionCount(storage,
                                   module_context::userScratchPath(),
                                   module_context::userHomePath(),
                                   options().projectSharingEnabled(),
                                   onSessionCountChanged);

   using boost::bind;
   using namespace module_context;
   ExecBlock initBlock;
   initBlock.addFunctions()
      (bind(registerRpcMethod, "get_new_session_url", getNewSessionUrl))
      (bind(registerRpcMethod, "get_active_sessions", getActiveSessions))
      (bind(registerRpcMethod, "set_session_label", setSessionLabel))
      (bind(registerRpcMethod, "delete_session_dir", deleteSessionDir))
      (bind(registerRpcMethod, "update_session_launch_params", updateSessionLaunchParams))
   ;
   return initBlock.execute();
}


} // namespace multi_session
} // namespace modules
} // namespace session
} // namespace rstudio
