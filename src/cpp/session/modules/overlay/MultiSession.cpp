/*
 * MultiSession.cpp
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

#include "MultiSession.hpp"

#include <boost/foreach.hpp>
#include <boost/bind.hpp>
#include <boost/shared_ptr.hpp>

#include <core/Error.hpp>
#include <core/Exec.hpp>

#include <core/system/Environment.hpp>

#include <core/r_util/RActiveSessions.hpp>

#include <r/RSexp.hpp>
#include <r/RRoutines.hpp>

#include <session/SessionScopes.hpp>
#include <session/SessionOptions.hpp>
#include <session/RVersionSettings.hpp>

#include <session/SessionModuleContext.hpp>
#include <session/SessionSourceDatabase.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace multi_session {

namespace {

// get active sessions
SEXP rs_activeSessions()
{
   // sessions to return
   std::vector<std::string> activeSessions;

   // get referrer as the base url
   std::string hostPageUrl = core::system::getenv("RSTUDIO_HTTP_REFERER");

   // function for converting to session id
   r_util::FilePathToProjectId filePathToProjectId =
               session::filePathToProjectId(options().userScratchPath(),
                                            FilePath(options().getOverlayOption(
                                                  kSessionSharedStoragePath)));

   using namespace core::r_util;
   ActiveSessions active(options().userScratchPath());
   std::vector<boost::shared_ptr<ActiveSession> > sessions = active.list(
                                        module_context::userHomePath());
   BOOST_FOREACH(boost::shared_ptr<ActiveSession> pSession, sessions)
   {
      // project
      std::string project = pSession->project();

      // session scope from project
      r_util::SessionScope scope = r_util::SessionScope::fromProject(
                           project, pSession->id(), filePathToProjectId);

      // create url
      std::string url = r_util::createSessionUrl(hostPageUrl, scope);

      // add to map
      activeSessions.push_back(project + ": " + url);
   }


   // return the map
   r::sexp::Protect rProtect;
   return r::sexp::create(activeSessions, &rProtect);

}


Error getNewSessionUrl(const json::JsonRpcRequest& request,
                       json::JsonRpcResponse* pResponse)
{
   // read params
   bool isProject;
   std::string hostPageUrl, directory;
   json::Value rVersionJson;
   Error error = json::readParams(request.params,
                                  &hostPageUrl,
                                  &isProject,
                                  &directory,
                                  &rVersionJson);
   if (error)
      return error;

   // allocate a new session
   std::string id;
   error = module_context::activeSessions().create(
                                 isProject ? directory : kProjectNone,
                                 directory,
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
      std::string version, rHome;
      Error error = json::readObject(rVersionJson.get_obj(),
                                     "version", &version,
                                     "r_home", &rHome);
      if (!error)
      {
         // get the session and set the version
         boost::shared_ptr<r_util::ActiveSession> pSession =
                                 module_context::activeSessions().get(id);
         pSession->setRVersion(version, rHome);

         // if we had a project directory as well then
         // set it's version (this is necessary because
         // project versions override session versions)
         if (isProject)
         {
            RVersionSettings verSettings(
                                   options().userScratchPath(),
                                   FilePath(options().getOverlayOption(
                                               kSessionSharedStoragePath)));
            verSettings.setProjectLastRVersion(directory,
                                               version,
                                               rHome);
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

   // enumerate active sessions
   using namespace r_util;
   json::Array sessionsJson;
   std::vector<boost::shared_ptr<ActiveSession> > sessions =
      ActiveSessions(options().userScratchPath()).list(module_context::userHomePath());
   BOOST_FOREACH(boost::shared_ptr<ActiveSession> pSession, sessions)
   {
      // create a scope for this session (need for the url)
      ProjectId projectId = session::projectToProjectId(
                                         options().userScratchPath(),
                                         FilePath(options().getOverlayOption(
                                                  kSessionSharedStoragePath)),
                                         pSession->project());
      using namespace r_util;
      SessionScope scope = SessionScope::fromProjectId(projectId,
                                                       pSession->id());

      // create session json
      json::Object sessionJson;
      sessionJson["url"] = createSessionUrl(hostPageUrl, scope);

      if (scope.isProjectNone())
      {
         sessionJson["project"] = json::Value();
         sessionJson["display_name"] = pSession->workingDir();
      }
      else
      {
         sessionJson["project"] = scope.project();
         sessionJson["display_name"] = pSession->project();
      }

      sessionJson["working_dir"] = pSession->workingDir();
      sessionJson["running"] = pSession->running();
      sessionJson["last_used"] = pSession->lastUsed();
      sessionJson["r_version"] = pSession->rVersion();
      sessionJson["r_version_home"] = pSession->rVersionHome();

      // add to sessions
      sessionsJson.push_back(sessionJson);
   }

   // return sesssions
   pResponse->setResult(sessionsJson);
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

   r_util::ActiveSessions sessions(userScratchPath());
   size_t count = sessions.list(userHomePath()).size();
   (*pSessionInfo)["active_session_count"] =  numberTo<int>(count, 1);
}


} // anonymous namespace

Error initialize()
{
   // regsiter rs_activeSessions
   r::routines::registerCallMethod(
            "rs_activeSessions",
            (DL_FUNC) rs_activeSessions,
            0);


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

   // track the active session count
   r_util::trackActiveSessionCount(module_context::userScratchPath(),
                                   module_context::userHomePath(),
                                   onSessionCountChanged);

   using boost::bind;
   using namespace module_context;
   ExecBlock initBlock ;
   initBlock.addFunctions()
      (bind(registerRpcMethod, "get_new_session_url", getNewSessionUrl))
      (bind(registerRpcMethod, "get_active_sessions", getActiveSessions))
   ;
   return initBlock.execute();
}


} // namespace multi_session
} // namespace modules
} // namespace session
} // namespace rstudio
