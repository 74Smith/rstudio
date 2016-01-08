/*
 * WorkspacesApi.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "WorkspacesApi.hpp"

#include <core/Error.hpp>
#include <core/system/Environment.hpp>

#include <session/SessionWorkspaces.hpp>

#include "WorkspacesOptions.hpp"

#include <core/text/DcfParser.hpp>

using namespace rstudio::core ;

namespace rstudio {
namespace session {
namespace workspaces {
namespace api {

namespace {

// return the path of the directory containing active session storage
FilePath activeSessionsDir()
{
   return core::r_util::ActiveSessions(options().userScratchPath()).storagePath();
}

// return the directory where the recent projects MRU is stored
// (returns an empty FilePath if the directory doesn't exist)
FilePath recentProjectsDir()
{
   using namespace core;
   FilePath monitoredPath = options().userScratchPath().childPath(kMonitoredPath);
   if (!monitoredPath.exists())
      return FilePath();
   FilePath listsPath = monitoredPath.childPath(kListsPath);
   if (!listsPath.exists())
      return FilePath();

   return listsPath;
}

// return the directory where shared projects are stored
// (returns an empty FilePath if the directory doesen't exist)
FilePath sharedProjectsDir()
{
   FilePath dir = workspaces::getSharedProjectsPath(options().sharedStoragePath());
   if (!dir.exists())
      return FilePath();
   else
      return dir;
}

// return the directory of the DCF file containing the publishing history
// (returns an empty FilePath if the directory doesen't exist)
FilePath recentlyPublishedDir()
{
   // first the main config dir
   FilePath configDir;
   std::string xdgConfigHome = core::system::getenv("XDG_CONFIG_HOME");
   if (!xdgConfigHome.empty())
   {
      configDir = FilePath::resolveAliasedPath(xdgConfigHome,
                                               options().userHomePath());
   }
   else
   {
      configDir = options().userHomePath().childPath(".config");
   }

   // if it doesn't exist return nothing
   if(!configDir.exists())
      return FilePath();

   // now the deployments dir (return nothing if it doesn't exist)
   FilePath publishedDir = configDir.childPath("R/connect/deployments");
   if (!publishedDir.exists())
      return FilePath();

   // return the path
   return publishedDir;
}



} // anonymous namespace


json::Object getConfig()
{
   json::Object configJson;
   configJson["reuseSessionsForProjectLinks"] =
         workspaces::getReuseSessionsForProjectLinks(
                                       options().userScratchPath());
   return configJson;
}

// Note that existing sessions can be "hijacked" to open another
// project (or create a new project) by appending an appropriate
// "action" parmameter to the session URL. For example:
//
// http://localhost:8787/s/d5de84bcde2a7e15fb5bf/?action=new_project
// http://localhost:8787/s/d5de84bcde2a7e15fb5bf/?action=open_project
// http://localhost:8787/s/d5de84bcde2a7e15fb5bf/?action=switch_project&id=d5de8eb6aca17
//
// You receive a project id suitable for inclusion in a switch_project
// URL when retreiving the list of recent / shared projects
//
json::Array getActiveSessions(const std::string& hostPageUrl)
{
   return session::workspaces::getActiveSessions(
            options().userHomePath(),
            options().userScratchPath(),
            options().sharedStoragePath(),
            options().allowProjectSharing(),
            hostPageUrl);
}

Error createNewSession(const std::string& hostPageUrl,
                       std::string* pNewSessionUrl)
{
   // allocate a new session
   using namespace r_util;
   std::string id;
   ActiveSessions sessions(options().userScratchPath());
   Error error = sessions.create(kProjectNone, "~", &id);
   if (error)
      return error;

   // get the session scope
   r_util::SessionScope scope = r_util::SessionScope::projectNone(id);

   // return the url
   *pNewSessionUrl = r_util::createSessionUrl(hostPageUrl, scope);
   return Success();
}

Error getRecentProjects(core::json::Array* pRecentProjects)
{
   return session::workspaces::getRecentProjects(
            options().userHomePath(),
            options().userScratchPath(),
            options().sharedStoragePath(),
            pRecentProjects);
}

Error getSharedProjects(int maxRecords,
                        core::json::Array* pSharedProjects)
{
   return session::workspaces::getSharedProjects(
            maxRecords,
            options().sharedStoragePath(),
            pSharedProjects);
}


bool completeRecentlyPublishedRecord(json::Object* pRecord)
{
   // alias the record for easier insertion
   json::Object& record = *pRecord;

   // get the appPath value
   std::string appPath;
   Error error = json::readObject(record, "appPath", &appPath);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   // convert to directory path
   FilePath appDir = FilePath::resolveAliasedPath(
                              appPath, options().userHomePath());
   if (!appDir.isDirectory())
      appDir = appDir.parent();


   // see if it's associated with a project
   while (!appDir.empty())
   {
      if (!r_util::projectFromDirectory(appDir).empty())
      {
         std::string projectDir = FilePath::createAliasedPath(
                                       appDir, options().userHomePath());
         record["projectDirectory"] = projectDir;
         r_util::ProjectId projectId = projectToProjectId(
                                         options().userScratchPath(),
                                         options().sharedStoragePath(),
                                         projectDir);
         record["projectId"] = projectId.asString();
         break;
      }

      // next up
      appDir = appDir.parent();
   }

   return true;
}

bool recordRecentlyPublishedField(
   const std::pair<std::string,std::string>& field,
   size_t maxRecords,
   json::Object* pPendingRecord,
   json::Array* pRecords)
{
   // empty field may mean a record delimiter
   if (field.first.empty())
   {
      // if we have a pending record then add it
      if (!pPendingRecord->empty())
      {
         // validate and complete record then add it
         if(completeRecentlyPublishedRecord(pPendingRecord))
            pRecords->push_back(*pPendingRecord);

         // clear for next record
         pPendingRecord->clear();

         // terminate if we are at the max
         if (pRecords->size() >= maxRecords)
            return false;
      }
   }
   // otherwise this is a non-empty field, insert it into the pending record
   else
   {
      pPendingRecord->insert(field);
   }

   // continue parsing
   return true;
}

Error getRecentlyPublished(int maxRecords,
                           core::json::Array* pRecentlyPublished)
{
   // get the path to the rsconnect deployment history
   // (return an empty list if there is no history path)
   FilePath publishedDir = recentlyPublishedDir();
   if (publishedDir.empty())
      return Success();

   // get the path to history.dcf
   FilePath historyFile = publishedDir.childPath("history.dcf");
   if (!historyFile.exists())
      return Success();

   // read the dcf file
   std::string dcfFileContents;
   Error error = core::readStringFromFile(historyFile, &dcfFileContents);
   if (error)
      return error;

   // parse the records from it
   std::string userErrMsg;
   json::Object pendingRecordJson;
   error = text::parseDcfFile(dcfFileContents,
                              true,
                              boost::bind(recordRecentlyPublishedField,
                                _1,
                                maxRecords,
                                &pendingRecordJson,
                                pRecentlyPublished),
                              &userErrMsg);
   if (error)
      error.addProperty("message", userErrMsg);
   return error;
}


void checkForChanges()
{
   // The interface and mechanics of checkForChanges are TBD. Here are the requirements and
   // some implementaiton pointers:
   //
   // We'll want the various lists dislplayed on the home page to be "live" such that
   // new entires (i.e. things that were just shared with me) are automatically displayed
   // when they come into existence. The client will therefore need to either poll or
   // long-poll the server for changes.
   //
   // How will the server know there are changes? There are two mechanisms for this:
   //
   // (1) Use a file monitor on the various underlying directories; and/or
   //
   // (2) In the case where file monitoring doesn't work (e.g. load balanced
   // configuration where the changes are made from another node) then we'd need
   // to poll directory listings directly.
   //
   // We want to rely on file monitoring when possible because of it's zero-latency
   // and use directly listings as a fallback that strikes a balance between liveness
   // and pounding the filesystem.
   //
   // Our file monitoring interface is here:
   //
   // https://github.com/rstudio/rstudio/blob/master/src/cpp/core/include/core/system/FileMonitor.hpp
   //
   // The paths to the various places on the filesystem that will require monitoring can be
   // obtain from the following helper functions within this translation unit. All of these
   // directories can be non-recursively monitored and any change in them should result in
   // a full re-read of their underlying data
   //
   // activeSessionsDir()
   // recentProjectsDir()
   // sharedProjectsDir()
   // recentlyPublishedDir()
   //
   // An important design decision is where/how to initiate checking for changes. When
   // using file monitoring the call to file_monitor::checkForChanges is *extremely*
   // cheap so could happen quite frequently (sub-second). However, when we are not
   // able to rely on file monitoring it's quite expensive (4 directory scans) so
   // should be done far less frequently.
   //
   // Note that both forms of change detection should be used, and the call to
   // checkForChanges may need a flag indicating which type to use. Note also that
   // to get checkForChanges called you'll need to add a scheduled command to the
   // web server (see existing examples of this in WorkspacesServer.cpp)
   //
   //


}

} // namespace api
} // namespace workspaces
} // namespace session
} // namespace rstudio
