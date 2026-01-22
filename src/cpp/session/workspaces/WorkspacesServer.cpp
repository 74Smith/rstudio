/*
 * WorkspacesServer.cpp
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

#include "WorkspacesServer.hpp"

#include <iostream>

#include <core/DistributedEvents.hpp>
#include <shared_core/Error.hpp>
#include <core/PeriodicCommand.hpp>
#include <core/FileLock.hpp>
#include <core/text/TemplateFilter.hpp>
#include <core/http/CSRFToken.hpp>

#include <core/r_util/RActiveSessions.hpp>

#include <core/json/JsonRpc.hpp>

#include <session/SessionDistributedEvents.hpp>
#include <session/SessionWorkspaces.hpp>
#include <session/SessionScopes.hpp>
#include <session/SessionConstants.hpp>
#include <session/projects/ProjectsSettings.hpp>

#include "WorkspacesApi.hpp"
#include "WorkspacesOptions.hpp"
#include "WorkspacesHome.hpp"

#include "workspaces-config.h"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace workspaces {

namespace {

bool s_serverStopping = false;

std::shared_ptr<r_util::IActiveSessionsStorage> activeSessionsStorage()
{
   using namespace rstudio::core::r_util;
   using namespace rstudio::core::system;

   std::shared_ptr<IActiveSessionsStorage> storage;
   FilePath scratchPath = options().userScratchPath();

   if (options().sessionUseFileStorage())
      storage.reset(new FileActiveSessionsStorage(scratchPath, session::filePathToProjectId(options().userScratchPath(), options().sharedStoragePath())));
   else
   {
      User user;
      Error error = User::getCurrentUser(user);
      if (error)
      {
         LOG_ERROR(error);
         return std::shared_ptr<r_util::IActiveSessionsStorage>();
      }

      storage.reset(new r_util::RpcActiveSessionsStorage(user, scratchPath, r_util::RpcActiveSessionsStorage::getDefaultRpcFunc()));
   }

   return storage;
}

bool validateConnection(
      boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   if (options().limitRpcClientUid() != -1)
   {
      if (pConnection->request().remoteUid() != options().limitRpcClientUid())
      {
         LOG_ERROR_MESSAGE("Connection to workspaces with unauthorized remoteUid: " + pConnection->request().remoteUid());

         http::Response& response = pConnection->response();
         response.setError(http::status::Unauthorized, "Unauthorized");
         pConnection->writeResponse();
         return false;
      }
   }

   return true;
}

namespace {

using namespace r_util;

boost::shared_ptr<ActiveSession> activeSession(
      const ProjectId& projectId,
      const std::string& id,
      const std::vector<boost::shared_ptr<ActiveSession> >& sessions)
{
   BOOST_FOREACH(boost::shared_ptr<ActiveSession> pSession, sessions)
   {
      ProjectId sessionProjectId = projectToProjectId(
                                         options().userScratchPath(),
                                         options().sharedStoragePath(),
                                         pSession->project());

      if (sessionProjectId == projectId && pSession->id() == id)
         return pSession;
   }

   return boost::shared_ptr<ActiveSession>();
}

boost::shared_ptr<ActiveSession> activeSessionForProjectId(
      const ProjectId& projectId,
      const std::vector<boost::shared_ptr<ActiveSession> >& sessions)
{
   BOOST_FOREACH(boost::shared_ptr<ActiveSession> pSession, sessions)
   {
      ProjectId sessionProjectId = projectToProjectId(
                                         options().userScratchPath(),
                                         options().sharedStoragePath(),
                                         pSession->project());
      if (sessionProjectId == projectId)
         return pSession;
   }

   return boost::shared_ptr<ActiveSession>();
}

boost::shared_ptr<ActiveSession> lastActiveSession(
      const std::vector<boost::shared_ptr<ActiveSession> >& sessions)
{
   boost::shared_ptr<ActiveSession> pSelectedSession;
   BOOST_FOREACH(boost::shared_ptr<ActiveSession> pSession, sessions)
   {
      // skip shared projects when project sharing is disabled (this allows us
      // to recover when our most recently opened project was a shared project)
      if (!options().allowProjectSharing() &&
          r_util::isSharedPath(pSession->project(), options().userHomePath()))
      {
         continue;
      }

      if (!pSelectedSession)
         pSelectedSession = pSession;
      else if (pSession->lastUsed() > pSelectedSession->lastUsed())
         pSelectedSession = pSession;
   }

   return pSelectedSession;
}

bool sessionNotExecuting(const boost::shared_ptr<ActiveSession> pSession)
{
   return !pSession->executing();
}

boost::shared_ptr<ActiveSession> idleSession(
      const std::vector<boost::shared_ptr<ActiveSession> >& sessions)
{
   // reverse iterate and look for a session that isn't executing
   std::vector<boost::shared_ptr<ActiveSession> >::const_reverse_iterator it =
       std::find_if(sessions.rbegin(), sessions.rend(), sessionNotExecuting);

   if (it != sessions.rend())
      return *it;
   else
      return boost::shared_ptr<ActiveSession>();
}

//#define SESSION_SCOPE_TRACE 1

#ifdef SESSION_SCOPE_TRACE
#define TRACE(message) { std::cerr << message << std::endl;  }
#else
#define TRACE(message)
#endif

void validatedScopeFromSession(boost::shared_ptr<ActiveSession> pSession,
                      r_util::SessionScope* pScope)
{
   // create the scope
   *pScope = r_util::SessionScope::fromProject(
              pSession->project(),
              pSession->id(),
              session::filePathToProjectId(options().userScratchPath(),
                                           options().sharedStoragePath()));
   // validate that the session open is going to work (otherwise we
   // could get into an infinite redirect loop trying to open the
   // same project over and over again). this runs the exact same
   // code as sessions options does at startup to validate
   FilePath userHomePath = options().userHomePath();
   FilePath userScratchPath = options().userScratchPath();
   FilePath sharedStoragePath = options().sharedStoragePath();
   std::string projectPath;
   core::r_util::SessionScopeState scopeState =
         r_util::validateSessionScope(activeSessionsStorage(),
                                      *pScope,
                                      userHomePath,
                                      userScratchPath,
                                      session::projectIdToFilePath(
                                         userScratchPath,
                                         sharedStoragePath),
                                      options().allowProjectSharing(),
                                      &projectPath);

   if (scopeState != core::r_util::ScopeValid)
   {
      TRACE("Unable to validate session scope");

      LOG_ERROR_MESSAGE("Error validating session scope for id: " + pSession->id() + " user scratch path: " + userScratchPath.getAbsolutePath() +
                           (scopeState == core::r_util::ScopeInvalidSession ? " invalid session" : " invalid project"));

      // invalid so reset scope to empty
      *pScope = r_util::SessionScope();
   }
   else
   {
      TRACE("Validated session scope");
   }
}


void handleFileRequest(const http::Request& request, http::Response* pResponse)
{
   // get the uri and strip the query string
   std::string uri = request.uri();
   std::size_t pos = uri.find("?");
   if (pos != std::string::npos)
      uri.erase(pos);

   // TODO: [new-homepage] eliminate changes before releasing!!!
   auto neo = boost::algorithm::starts_with(request.virtualPath(), "/s");
   auto filepath = neo ? options().wwwPath().completePath("../homepage/dist") : options().wwwPath();

   // auto-append index.htm to request for root location
   const char * const kIndexFile = neo ? "index.html" :  "index.htm";
   if (uri == kWorkspacesHome)
      uri += kIndexFile;

   // the main page (and its debug variant in debug builds) have template fields to expand
   std::string mainPage = std::string(kWorkspacesHome) + kIndexFile;
   if (uri == mainPage ||
       uri == (kWorkspacesHome "debug.htm"))
   {
      // this is the main page, so run it through a filter
      std::map<std::string, std::string> vars;

      // read existing CSRF token
      std::string csrfToken = core::http::getCSRFTokenCookie(request);
      vars["csrf_token"] = string_utils::htmlEscape(csrfToken, true /* isAttribute */);
      vars["csrf_token_meta"] = kCSRFTokenCookie;

      // pass admin legacy homepage setting to client
      vars["admin_use_legacy_homepage"] = options().useLegacyHomepage() ? "true" : "false";

      // disable caching so the CSRF token isn't cached
      pResponse->setNoCacheHeaders();

      // return the index page with the token
      pResponse->setFile(filepath.completePath(
            uri.substr(uri.rfind('/') + 1)),
            request, text::TemplateFilter(vars));
   }
   else
   {
      http::util::fileRequestHandler(
                     filepath.getAbsolutePath(),
                     kWorkspacesHome,
                     request, pResponse);
   }

   if (pResponse->contentType() == "text/html")
   {
      // add additional headers for HTML files (defend against clickjacking)
      pResponse->setFrameOptionHeaders(options().wwwFrameOrigin());
   }
}

} // anonymous namespace


Error defaultSessionScopeUrl(const ProjectId& projectId,
                             const std::string& id,
                             std::string* pUrl)
{
   // determine scope
   using namespace r_util;
   using namespace session::projects;
   r_util::SessionScope scope;
   std::string urlSuffix;

   TRACE("ID: " + id);
   TRACE("Project: " + projectId.asString());

   // determine if this is a new user and get the first project path if so
   std::string firstProjectPath = api::copyFirstProjectTemplate().getAbsolutePath();

   // get all the active sessions
   ActiveSessions activeSessions(activeSessionsStorage(), options().userScratchPath());
   std::vector<boost::shared_ptr<ActiveSession> > sessions =
                               activeSessions.list(true);

   TRACE("Sessions: " + safe_convert::numberToString(sessions.size()));

   // determine whether we may be showing the server home page
   std::string showServerHomeSetting = kServerHomeNever;
   if (options().showUserHomePage())
   {
      showServerHomeSetting = workspaces::getShowServerHome();
   }
   bool showServerHome =
      (showServerHomeSetting == kServerHomeAlways) ||
      (showServerHomeSetting == kServerHomeSessions && sessions.size() > 1) ||
      (options().launcherSessionsEnabled()); // in launcher mode, always show the home page
   TRACE(std::string("ShowServerHome: ") + (showServerHome ? "true" : "false"));

   // determine whether we are re-using sessions
   bool reuseIdleSessions = workspaces::getReuseSessionsForProjectLinks();
   TRACE(std::string("ReuseIdleSessions: ") + (reuseIdleSessions ? "true" : "false"));


   // see if this matches an active session exactly
   boost::shared_ptr<ActiveSession> pSession = activeSession(projectId,
                                                             id,
                                                             sessions);

   // no match yet
   if (!pSession)
   {
      TRACE("No exact session match, searching for another session with project");

      // perhaps we can find an existing session with this project?
      pSession = activeSessionForProjectId(projectId, sessions);

      // no match yet
      if (!pSession)
      {
         TRACE("No session with project");

         // if the user isn't looking for a specific project and
         // we aren't showing the home page then we can try to get
         // the most recently active session
         if (projectId.id().empty() && !showServerHome)
         {
            TRACE("Using last active session");

            pSession = lastActiveSession(sessions);
         }
      }
      else
      {
         TRACE("Found existing session with project");
      }
   }

   // if we have a session then create a scope for it and then validate it
   if (pSession)
      validatedScopeFromSession(pSession, &scope);

   // if we don't have a scope yet then we need to allocate a new session
   if (scope.empty())
   {
      // resolve which project to open in the absence of any sessions
      ProjectsSettings projSettings(options().userScratchPath());
      std::string nextSessionProject = projSettings.nextSessionProject();
      if (!firstProjectPath.empty())
         nextSessionProject = firstProjectPath;
      FilePath lastProjectPath = projSettings.lastProjectPath();
      std::string project;

      // if the url has a project in it then try to use that
      if (!projectId.id().empty())
      {
         if (projectId.id() == kProjectNoneId)
         {
            TRACE("Using project none");
            project = kProjectNone;
         }
         else
         {
            TRACE("Binding to project");
            FilePath userScratchPath = options().userScratchPath();
            FilePath sharedStoragePath = options().sharedStoragePath();
            project = session::projectIdToFilePath(
                     userScratchPath, sharedStoragePath)(projectId);
            if (!project.empty())
            {
               TRACE("Project: " + project);
            }
         }
      }

      // if this is a shared project that we do not have access to
      // return a permission denied error
      bool hasAccess = false;
      bool sharedProject = session::isSharedProject(options().sharedStoragePath(), projectId, &hasAccess);
      if (sharedProject && !hasAccess)
      {
         LOG_ERROR_MESSAGE("Shared project - denied access for: " + projectId.id());

         return systemError(boost::system::errc::permission_denied,
                            "You do not have permission to access the project. "
                            "Contact the project owner to request access.",
                            ERROR_LOCATION);
      }

      // if we are linking to a project from a url then hijack
      // an existing session if permitted and if possible
      boost::shared_ptr<ActiveSession> pIdleSession = idleSession(sessions);
      if (!project.empty() && (project != kProjectNone) &&
          reuseIdleSessions && pIdleSession)
      {
         // validate that the project we are targeting exists and can be accessed
         FilePath projectFilePath = FilePath::resolveAliasedPath(
                                 project,
                                 options().userHomePath());
         if (projectFilePath.exists() &&
             !r_util::projectFromDirectory(projectFilePath).isEmpty() &&
             (options().allowProjectSharing() ||
              !r_util::isSharedPath(projectFilePath.getAbsolutePath(),
                                    options().userHomePath())))
         {
            validatedScopeFromSession(pIdleSession, &scope);
            if (!scope.empty())
            {
               TRACE("Reclaiming existing session for project");
               urlSuffix += "?action=switch_project&id=" + projectId.asString();
            }
            else
            {
               TRACE("Failed to validate session scope, showing server home page");
               scope = session::workspaces::workspacesSessionScope();
               urlSuffix = (kWorkspaces "/");
            }
         }
         else
         {
            TRACE("Linked to project doesn't exist: " + project);
         }
      }

      // id we don't yet have a project and showHomePage is active
      // then resolve the scope to the home page
      else if (project.empty() && showServerHome)
      {
         TRACE("Showing server home page");
         scope = session::workspaces::workspacesSessionScope();
         urlSuffix = (kWorkspaces "/");
      }
      // use global hints to determine a default project to show
      else if (project.empty())
      {
         TRACE("Determining project from global hints");

         std::string projectFile;

         // We use nextSessionProject to migrate from v0.99a (that ensures
         // that we use the same project it was using during it's last
         // suspend operation). If nextSessionProject doesn't exist then
         // we check lastProjectPath (which would be populated by the
         // last quit operation)
         if (!nextSessionProject.empty())
         {
            projSettings.setNextSessionProject(""); // one shot
            projectFile = nextSessionProject;
         }
         else if (!lastProjectPath.isEmpty())
         {
            projSettings.setLastProjectPath(FilePath()); // one shot
            projectFile = FilePath::createAliasedPath(lastProjectPath,
                                                  options().userHomePath());
         }

         // if we have a project file then resolve it to a project dir
         if (!projectFile.empty())
         {
            // get an aliased version of the project parent
            FilePath projPath = FilePath::resolveAliasedPath(projectFile,
                                                             options().userHomePath());
            if (projPath.exists() && !projPath.isDirectory())
            {
               FilePath projDirPath = projPath.getParent();
               project = FilePath::createAliasedPath(projDirPath,
                                                     options().userHomePath());
            }
         }
      }

      // if we have a project then validate and add a new session for it
      if (scope.empty() && !project.empty() && (project != kProjectNone))
      {
         FilePath projPath = FilePath::resolveAliasedPath(project,
                                                          options().userHomePath());

         // verify that it exists and isn't a disallowed shared project
         if (projPath.exists() &&
             (options().allowProjectSharing() ||
              !r_util::isSharedPath(projPath.getAbsolutePath(),
                                    options().userHomePath())))
         {
            TRACE("Allocating new session for project");

            // allocate a session
            std::string id;
            Error error = activeSessions.create(project,
                                                project,
                                                &id);
            if (error)
            {
               LOG_ERROR_MESSAGE("Error creating new session for project: " + project + " error: " + error.getSummary());
               return error;
            }

            // create a scope from it
            boost::shared_ptr<ActiveSession> pNewSession = activeSessions.get(id);
            validatedScopeFromSession(pNewSession, &scope);
         }
         else
         {
            TRACE("Project doesn't exist (missing)");
         }
      }
   }

   // if we still don't have a scope then use project none
   if (scope.empty())
   {
      TRACE("Allocating a new session without a project");

      // allocate a session. pass initial = true so that
      // rsession can bind to the correct initial default
      // working dir (rather than the passed "~")
      std::string id;
      Error error = activeSessions.create(kProjectNone,
                                          "~",
                                          true,
                                          &id);
      if (error)
      {
         LOG_ERROR_MESSAGE("Error creating new session without a project");
         return error;
      }

      // create a scope from it
      scope = r_util::SessionScope::projectNone(id);
   }

   // return scope as url path
   *pUrl = r_util::urlPathForSessionScope(scope);
   *pUrl += urlSuffix;

   LOG_DEBUG_MESSAGE("Creating URL for new session: " + *pUrl);

   return Success();
}

void handleDefaultSessionScope(
         boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   // validate connection
   if (!validateConnection(ptrConnection))
      return;

   // get url parameters
   std::string project = ptrConnection->request().queryParamValue("project");
   std::string id = ptrConnection->request().queryParamValue("id");

   // get session scope url
   std::string url;
   Error error = defaultSessionScopeUrl(ProjectId(project), id, &url);
   if (!error)
   {
      ptrConnection->response().setContentType("text/plain");
      ptrConnection->response().setBody(url);
      ptrConnection->writeResponse();
   }
   else
   {
      LOG_ERROR(error);
      showErrorPage(error, ptrConnection->request(), ptrConnection->response());
      ptrConnection->writeResponse();
   }
}


void handleRpcRequest(
               boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   // validate connection
   if (!validateConnection(ptrConnection))
      return;

   // parse request
   json::JsonRpcRequest request;
   Error error = json::parseJsonRpcRequest(ptrConnection->request().body(), &request);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(ptrConnection->response()));
   }
   else if (request.method == kWorkspacesSessionStatusEventMethod)
   {
      json::Object eventJson;
      Error error = json::readParam(request.params, 0, &eventJson);
      if (error)
      {
         LOG_ERROR(error);
         json::setJsonRpcError(error, &(ptrConnection->response()));
      }
      else
      {
         LOG_DEBUG_MESSAGE("Received local session status event: " + eventJson.writeFormatted());
         using namespace server_core::sessions;

         SessionStatusEvent statusEvent;
         Error jsonError = SessionStatusEvent::fromJson(eventJson, &statusEvent);
         if (jsonError)
         {
            json::setJsonRpcError(error, &(ptrConnection->response()));
         }
         else
            api::updateSessionForStatusChange(statusEvent);
      }
   }
   else if (request.method == kWorkspacesSessionStatusUpdateMethod)
   {
      json::Object eventJson;
      Error error = json::readParam(request.params, 0, &eventJson);
      if (error)
      {
         LOG_ERROR(error);
         json::setJsonRpcError(error, &(ptrConnection->response()));
      }
      else
      {
         LOG_DEBUG_MESSAGE("Received session status update event: " + eventJson.writeFormatted());
         using namespace server_core::sessions;

         server_core::sessions::SessionStatusUpdate statusUpdate;
         Error jsonError = server_core::sessions::SessionStatusUpdate::fromJson(eventJson, &statusUpdate);
         if (jsonError)
         {
            LOG_DEBUG_MESSAGE("Received json error in session status update: " + jsonError.asString());
            json::setJsonRpcError(error, &(ptrConnection->response()));
         }
         else
            api::applySessionStatusUpdate(statusUpdate);

      }
   }
   else if (request.method == kWorkspacesGetSessionInfoMethod)
   {
      //send back the reponse
      json::Object eventJson;
      Error error = json::readParam(request.params, 0, &eventJson);
      if (error)
      {
         LOG_ERROR(error);
         json::setJsonRpcError(error, &(ptrConnection->response()));
      }

      std::string user;
      error = json::readObject(eventJson,
                                  "user", user);
      if (error)
      {
         LOG_ERROR(error);
         json::setJsonRpcError(error, &(ptrConnection->response()));
      }

      system::User userInfo;
      error = core::system::User::getUserFromIdentifier(user,userInfo);
      if (error)
      {
         LOG_ERROR(error);
         json::setJsonRpcError(error, &(ptrConnection->response()));
      }

      json::Array result = session::workspaces::getActiveSessions(
               options().sessionUseFileStorage(),
               userInfo,
               options().userScratchPath(),
               options().sharedStoragePath(),
               r_util::RpcActiveSessionsStorage::getDefaultRpcFunc(),
               "",
               nullptr);

      ptrConnection->response().setNoCacheHeaders();
      ptrConnection->response().setContentType("application/json");
      std::stringstream str;
      result.writeFormatted(str);
      ptrConnection->response().setBody(str);
   }
   else
   {
      error = Error(json::errc::MethodNotFound, ERROR_LOCATION);
      error.addProperty("method", request.method);
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(ptrConnection->response()));
   }

   ptrConnection->writeResponse();
}

bool refreshLocks()
{
   FileLock::refresh();
   return true;
}

void pageNotFoundHandler(const http::Request& request,
                         http::Response* pResponse)
{
   std::string csrfToken = core::http::getCSRFTokenCookie(request);
   std::ostringstream os;
   std::map<std::string, std::string> vars;
   vars["username"] = request.headerValue(kRStudioUserIdentityDisplay);
   vars["request_uri"] = string_utils::jsLiteralEscape(request.uri());
   vars["base_uri"] = string_utils::jsLiteralEscape(request.baseUri(core::http::BaseUriUse::External));
   vars["csrf_token"] = string_utils::htmlEscape(csrfToken, true /* isAttribute */);
   vars["csrf_token_meta"] = kCSRFTokenCookie;

   FilePath notFoundTemplate = options().wwwPath().completeChildPath("404.htm");
   core::Error err = core::text::renderTemplate(notFoundTemplate, vars, os);

   if (err)
   {
      // if we cannot display the 404 page log the error
      // note: this should never happen in a proper deployment
      LOG_ERROR(err);
   }
   else
   {
      std::string body = os.str();
      pResponse->setContentType("text/html");
      pResponse->setBodyUnencoded(body);
   }

   // set 404 status even if there was an error showing the proper not found page
   pResponse->setStatusCode(core::http::status::NotFound);
}

} // anonymous namespace

Server& server()
{
   static Server instance;
   return instance;
}

Server::Server()
   : httpServer_("RStudio Workspaces",
                 std::string(),
                 core::FileMode::ALL_READ_WRITE),
     terminationSignalSet_(httpServer_.ioContext())
{
   // wait for termination signals
   addTerminationSignal(SIGINT);
   addTerminationSignal(SIGTERM);
   addTerminationSignal(SIGQUIT);
   addTerminationSignal(SIGUSR1);
   addTerminationSignal(SIGUSR2);
   terminationSignalSet_.async_wait(
        boost::bind(&Server::handleTerminationSignal, this,
                                    boost::asio::placeholders::error));

   // setup a response filter to record the time of the last request
   recordLastRequestTime();
   httpServer_.setResponseFilter(boost::bind(&Server::recordLastRequestTime,
                                             this));

   // scheduler should look for work every 100ms
   boost::posix_time::milliseconds interval(100);
   httpServer_.setScheduledCommandInterval(interval);

   httpServer_.addScheduledCommand(boost::shared_ptr<ScheduledCommand>(
                  new PeriodicCommand(FileLock::getRefreshRate(),
                  refreshLocks)));

   httpServer_.setNotFoundHandler(pageNotFoundHandler);
}

Error Server::init()
{
   FilePath streamPath = workspacesLocalStreamPath(core::system::username());
   Error error =  httpServer_.init(streamPath);
   if (error)
   {
      LOG_ERROR_MESSAGE("Init failed to init http server with local stream path: " + streamPath.getAbsolutePath());
      return error;
   }

   LOG_DEBUG_MESSAGE("Listening for http requests on local stream path: " + streamPath.getAbsolutePath());

   // register workspaces api entry points
   httpServer_.addHandler(kWorkspacesPath kWorkspacesRpc, handleRpcRequest);
   httpServer_.addHandler(kWorkspacesPath kWorkspacesDefaultSessionScope,
                          handleDefaultSessionScope);

   // register api handlers that should always be enabled, even if the home page is disabled
   httpServer_.addHandler(kWorkspacesHomeModel, home::modelRequestHandler);

   // register api and file handlers if home page is enabled
   if (options().showUserHomePage())
   {
      httpServer_.addBlockingHandler(kWorkspacesHomeNewSessionUrl,
                                     home::newSessionUrlRequestHandler);

      httpServer_.addBlockingHandler(kWorkspacesHomeNewSession,
                                     home::newSessionRequestHandler);

      httpServer_.addBlockingHandler(kWorkspacesHomeSetSessionLabel,
                                     home::setSessionLabelRequestHandler);

      httpServer_.addBlockingHandler(kWorkspacesHomeDeleteSessionDir,
                                     home::deleteSessionDirRequestHandler);

      httpServer_.addBlockingHandler(kWorkspacesHomeWriteNotebookPath,
                                     home::writeNotebookPathHandler);

      httpServer_.addHandler(kWorkspacesHomeShutdownSessions,
                             home::shutdownSessionsRequestHandler);

      httpServer_.addHandler(kWorkspacesHomeKillSessions,
                             home::killSessionsRequestHandler);

      httpServer_.addHandler(kWorkspacesHomeSuspendSessions,
                             home::suspendSessionsRequestHandler);

      httpServer_.addHandler(kDistributedEventsEndpoint,
                             distributed_events::fireDistributedEventAsync);

      httpServer_.addBlockingHandler(kWorkspacesHomeUpdateLaunchParams,
                                     home::updateSessionLaunchParamsHandler);

      httpServer_.addBlockingHandler(kWorkspacesHomeDownloadSession,
                                     home::downloadSessionRequestHandler);

      httpServer_.addHandler(kWorkspacesHomeCloseProject,
                                     home::closeProjectHandler);

      error = distributed_events::initializeAsync(home::handleEvent);
      if (error)
         LOG_ERROR(error);

      httpServer_.addBlockingHandler(kWorkspacesPath, handleFileRequest);
   }

   return Success();
}

void Server::addScheduledCommand
      (boost::shared_ptr<core::ScheduledCommand> pCmd)
{
   httpServer_.addScheduledCommand(pCmd);
}


Error Server::run(boost::function<void()> onBeforeStop)
{
   boost::asio::io_context timerCtx;
   boost::asio::steady_timer timer(timerCtx, std::chrono::minutes(1));

   std::function<void(const boost::system::error_code&)> handler;

   handler = [this, &timer, &handler](const boost::system::error_code& ec)
   {
      if (!ec)
      {
         this->checkForTimeout();
         timer.expires_after(std::chrono::minutes(1));
         timer.async_wait(handler);
      }
   };
   timer.async_wait(handler);

   std::thread timerThread([&timerCtx]()
   {
     timerCtx.run();
   });

   onBeforeStop_ = onBeforeStop;

   // Run one additional worker thread for the IO service (plus this one). This
   // allows us to e.g. accept new model requests or serve static assets while
   // waiting on Launcher requests.
   Error error = httpServer_.run(1);
   if (error)
   {
      return error;
   }
   httpServer_.ioContext().run();

   timerCtx.stop();
   timerThread.join();

   return Success();
}

void Server::stopServer()
{
   s_serverStopping = true;
   if (onBeforeStop_)
      onBeforeStop_();

   httpServer_.stop();
}

bool Server::stopping()
{
   return s_serverStopping;
}

void Server::addTerminationSignal(int sig)
{
   boost::system::error_code ec;
   terminationSignalSet_.add(sig, ec);
   if (ec)
   {
      Error error(ec, ERROR_LOCATION);
      error.addProperty("signal", sig);
      LOG_ERROR(error);
   }
}

void Server::handleTerminationSignal(const boost::system::error_code& ec)
{
   if (!ec)
   {
      LOG_DEBUG_MESSAGE("Handling termination signal to stop server");
      stopServer();
   }
   else
   {
      LOG_ERROR(Error(ec, ERROR_LOCATION));
   }
}

bool Server::checkForTimeout()
{
   // Clear any sessions we found that were invalid...
   api::clearInvalidSessions();

   std::int64_t lastRequestTime = lastRequestTime_.load(std::memory_order_relaxed);

   if ((lastRequestTime + options().timeout()) < now())
   {
      LOG_DEBUG_MESSAGE("Stopping server due to timeout");
      stopServer();
      return false;
   }
   else
   {
      return true;
   }
}

void Server::recordLastRequestTime()
{
   lastRequestTime_.store(now(), std::memory_order_relaxed);
}

std::int64_t Server::now()
{
   auto nowPtime = boost::posix_time::microsec_clock::universal_time();
   auto epoch = boost::posix_time::from_time_t(0);
   return (nowPtime - epoch).total_microseconds();
}

void showErrorPage(const core::Error& error,
                   const core::http::Request& request,
                   core::http::Response& response)
{
   std::string csrfToken = core::http::getCSRFTokenCookie(request);
   std::ostringstream os;
   std::map<std::string, std::string> vars;
   vars["username"] = request.headerValue(kRStudioUserIdentityDisplay);
   vars["error_message"] = error.getSummary();
   vars["error_description"] = error.getProperty("description");
   vars["request_uri"] = string_utils::jsLiteralEscape(request.uri());
   vars["base_uri"] = string_utils::jsLiteralEscape(request.baseUri(core::http::BaseUriUse::External));
   vars["csrf_token"] = string_utils::htmlEscape(csrfToken, true /* isAttribute */);
   vars["csrf_token_meta"] = kCSRFTokenCookie;

   FilePath errorTemplate = options().wwwPath().completeChildPath("error.htm");
   core::Error err = core::text::renderTemplate(errorTemplate, vars, os);
   if (err)
   {
      // if we cannot display the error page
      // simply display the textual representation of the error
      // note: this should never happen in a proper deployment
      LOG_ERROR(err);
      response.setError(error);
      return;
   }

   std::string body = os.str();

   response.setStatusCode(core::http::status::InternalServerError);
   response.setContentType("text/html");
   response.setBodyUnencoded(body);
}


} // namespace workspaces
} // namespace session
} // namespace rstudio
