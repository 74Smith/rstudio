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


bool getReuseSessionsForProjectLinks()
{
   return workspaces::getReuseSessionsForProjectLinks(
                              options().userScratchPath());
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

bool writeFieldsIntoMapVector(std::vector<std::vector<std::pair<std::string,std::string> > > * pVectorOfPairVectors,
                              const std::pair<std::string,std::string>& field,
                              std::vector<std::pair<std::string,std::string> >* pPairVector)
{
   if (field.first.empty())
   {
      if (!pPairVector->empty())
      {
         std::vector<std::pair<std::string,std::string> > newPairVector(*pPairVector);
         pVectorOfPairVectors->push_back(newPairVector);
         pPairVector->clear();
      }
      return true;
   }

   pPairVector->push_back(std::make_pair(field.first, field.second));
   return true;
}

bool writeFieldsIntoJsonArray(core::json::Array* pJsonArray,
                       const std::pair<std::string,std::string>& field,
                       std::vector<std::pair<std::string,std::string> >* pPairVector)
{
   // When we find an empty record that means we've reached
   // the end of a group of fields that will be associated with one JSON object.
   // So when this happens we create a JSON object from the vector that holds
   // all the property/value pairs and add that JSON objec to the JSON Array.
   // We then clear the vector so it can be used to hold property/value pairs
   // for the next object.
   if (field.first.empty())
   {
      if (!pPairVector->empty())
      {
         pJsonArray->push_back(core::json::toJsonObject(*pPairVector));
         pPairVector->clear();
      }
      return true;
   }

   pPairVector->push_back(std::make_pair(field.first, field.second));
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
   Error error = core::readStringFromFile(historyFile,
                                          &dcfFileContents,
                                          string_utils::LineEndingPosix);
   if (error)
   {
      return error;
   }

   typedef std::vector<std::pair<std::string,std::string> > Fields;
   Fields dcfFields;
   std::string errMsg;

#if UseJSON
   error = text::parseDcfFile(dcfFileContents,
                                    true,
                                    boost::bind(writeFieldsIntoJsonArray,
                                                 pRecentlyPublished, _1, &dcfFields),
                                    &errMsg);
   if (error)
      return error;

#else

   std::vector<std::vector<std::pair<std::string, std::string> > > vectorOfPairVectors;
   error = text::parseDcfFile(dcfFileContents,
                              true,
                              boost::bind(writeFieldsIntoMapVector,
                                          &vectorOfPairVectors, _1, &dcfFields),
                              &errMsg);

   if (error)
      return error;

   for(std::vector<std::vector<std::pair<std::string, std::string> > >::const_iterator it = vectorOfPairVectors.begin();
       it != vectorOfPairVectors.end();
       ++it)
   {
      core::json::Object jsonObject = core::json::toJsonObject(*it);
      jsonObject["associatedWithAProject"] = false;
      json::Object::iterator seqIt = jsonObject.find("appPath");
      if (seqIt != jsonObject.end() && seqIt->second.type() == core::json::StringType)
      {
         FilePath filePath = FilePath::resolveAliasedPath(seqIt->second.get_str(), options().userHomePath());
         if (!filePath.isDirectory())
         {
             filePath = filePath.parent();
         }
         while (!filePath.empty())
         {
             FilePath fp = core::r_util::projectFromDirectory(filePath);
             if (!fp.empty())
             {
                 fp = fp.parent(); // convert .Rproj to project directory
                 jsonObject["associatedWithAProject"] = true;
                 jsonObject["projectDirectory"] = FilePath::createAliasedPath(fp, options().userHomePath());
                 core::r_util::ProjectId projectId = projectToProjectId(options().userScratchPath(), options().sharedStoragePath(), fp.absolutePathNative());
                 jsonObject["projectId"] = projectId.asString();
                 break;
             }
             else
             {
                filePath = filePath.parent();
             }
         }
      }
      pRecentlyPublished->push_back(jsonObject);
   }

#endif


   //
   // TODO: we now have a path to the history dcf file, parse it and return
   // the specified number of records as json. See DcfParser here:
   //
   // https://github.com/rstudio/rstudio/blob/master/src/cpp/core/include/core/text/DcfParser.hpp
   //
   // You will want to take a look at boost::function and boost::bind before implementing
   // this. You can see them in action with DcfParser here:
   //
   // https://github.com/rstudio/rstudio/blob/master/src/cpp/core/text/DcfParser.cpp#L158-L183
   //
   // Note that beyond just getting the publish records, you'll also want to discover
   // whether the published items are situated within an RStudio project (so you can
   // know to open the project when opening the files). To do this you should:
   //
   // 1. Constract a FilePath object from the appPath field of the of the deployment record
   // 2. If it's a file rather than a directory, then convert it to the file's parent dir
   // 3. Check whether that directory contains an RStudio project, if it does you are done
   // 4. If it doesn't then look in the parent directory and do the same check. Continue
   //    this all the way up to the case where there is no parent.
   //
   // You can use core::r_util::projectFromDirectory to interrogate whether a given
   // directory contains a project (it returns either an empty FilePath if there is
   // no project or a FilePath pointing to the project file if there is one). Once
   // you have identified a directory than contains a project you can convert it to
   // a project id (which you'll need on the client to form the switch_project URL)
   // as we do here:
   //
   //   https://github.com/rstudio/rstudio-pro/blob/master/src/cpp/session/include/session/SessionWorkspaces.hpp#L321-L328
   //
   // Note that the userScratchPath and sharedStoragePath arguments are available from
   // options().userScratchPath() and options().sharedStoragePath() -- you'll see them
   // used elsewhere in this file.
   //
   // On the client side when you want to implement the "edit" gesture for recently
   // published items (i.e. clicking the hyperlink). This is done by appending
   // an edit_published url parameter to normal session URL (the value for
   // edit_published would be the appPath from the deployment record). When doing
   // this you'll need to establish which session to edit published items within:
   //
   // 1) If the published item is from a project and we have an active session
   //    associated with that project then use that one
   //
   // 2) If the published item is from a project and we can hijack an existing
   //    session then open the project and and edit the items in that session.
   //
   // 3) If the published item is not from a project then open it within the
   //    most recently used session (creating a new session if need be)
   //

   return Success();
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
