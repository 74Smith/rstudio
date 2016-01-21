/*
 * WorkspacesApi.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "WorkspacesApi.hpp"

#include <core/Error.hpp>
#include <core/system/Environment.hpp>
#include <core/system/FileMonitor.hpp>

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

// return the directory where user settings are stored
// (returns an empty FilePath if the directory doesn't exist)
FilePath userSettingsDir()
{
   using namespace core;
   FilePath monitoredPath = options().userScratchPath().childPath(kMonitoredPath);
   if (!monitoredPath.exists())
      return FilePath();
   FilePath userSettingsPath = monitoredPath.childPath(kUserSettingsDir);
   if (!userSettingsPath.exists())
      return FilePath();

   return userSettingsPath;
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

core::Error getSharedProjects(core::json::Array* pSharedProjects)
{
   return getSharedProjects(0, pSharedProjects);
}


Error getSharedProjects(int maxRecords,
                        core::json::Array* pSharedProjects)
{
   return session::workspaces::getSharedProjects(
            maxRecords,
            options().userHomePath(),
            options().userScratchPath(),
            options().sharedStoragePath(),
            pSharedProjects);
}


bool completeRecentlyPublishedRecord(
      std::set<std::pair<std::string,std::string> >* pObservedRecords,
      json::Object* pRecord)
{
   // alias the record for easier insertion
   json::Object& record = *pRecord;

   // get the appPath and account values
   std::string account, appPath, name;
   Error error = json::readObject(record,
                                  "account", &account,
                                  "appPath", &appPath,
                                  "name",    &name);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   // ensure that appPath is aliased
   if (!boost::algorithm::starts_with(appPath, "~"))
   {
      appPath = FilePath::createAliasedPath(FilePath(appPath),
                                            options().userHomePath());
      record["appPath"] = appPath;
   }

   // ignore if already observed
   if (pObservedRecords->find(std::make_pair(name, appPath)) !=
       pObservedRecords->end())
      return false;

   // if this is rpubs then ignore it (we don't currently have a
   // means of getting the published url for RPubs)
   if (account == "rpubs")
      return false;

   // convert to directory path
   FilePath appDir = FilePath::resolveAliasedPath(
                              appPath, options().userHomePath());

   // exclude if it doesn't exist
   if (!appDir.exists())
      return false;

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

   // add to observed set
   pObservedRecords->insert(std::make_pair(name, appPath));
   return true;
}

bool recordRecentlyPublishedField(
   const std::pair<std::string,std::string>& field,
   size_t maxRecords,
   std::set<std::pair<std::string,std::string> >* pObservedRecords,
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
         if(completeRecentlyPublishedRecord(pObservedRecords, pPendingRecord))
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
   std::set<std::pair<std::string, std::string> > observedRecords;
   error = text::parseDcfFile(dcfFileContents,
                              true,
                              boost::bind(recordRecentlyPublishedField,
                                _1,
                                maxRecords,
                                &observedRecords,
                                &pendingRecordJson,
                                pRecentlyPublished),
                              &userErrMsg);
   if (error)
      error.addProperty("message", userErrMsg);
   return error;
}

namespace {

bool noFilter(const FileInfo&)
{
   return true;
}

class FileChangeHandler : boost::noncopyable
{
public:
   FileChangeHandler()
   {
      activeSessionsDir_ = activeSessionsDir();
      recentProjectsDir_ = recentProjectsDir();
      userSettingsDir_ = userSettingsDir();
      sharedProjectsDir_ = sharedProjectsDir();
      recentlyPublishedDir_ = recentlyPublishedDir();
   }

   void onFilesChanged(
       const std::vector<core::system::FileChangeEvent>& changes,
       boost::function<void(const std::vector<ChangeType>&)> onChanges)
   {
      std::vector<ChangeType> changeTypes;
      BOOST_FOREACH(const core::system::FileChangeEvent& change, changes)
      {
         FilePath filePath(change.fileInfo().absolutePath());
         if (filePath.isWithin(activeSessionsDir_))
         {
            if (filePath.parent() == activeSessionsDir_)
            {
               changeTypes.push_back(ChangeTypeSessions);
            }
            else if (filePath.filename() == "running"   ||
                     filePath.filename() == "executing" ||
                     filePath.filename() == "last-used")
            {
               changeTypes.push_back(ChangeTypeSessionStatus);
            }
         }
         else if (filePath.isWithin(recentProjectsDir_))
         {
            changeTypes.push_back(ChangeTypeRecentProjects);
         }
         else if (filePath.isWithin(userSettingsDir_))
         {
            changeTypes.push_back(ChangeTypeUserSettings);
         }
         else if (filePath.isWithin(sharedProjectsDir_))
         {
            changeTypes.push_back(ChangeTypeSharedProjects);
         }
         else if (filePath.isWithin(recentlyPublishedDir_))
         {
            changeTypes.push_back(ChangeTypeRecentlyPublished);
         }
         else
         {
            LOG_WARNING_MESSAGE("Unexpected path for workspaces file monitor: "
                                + filePath.absolutePath());
         }
      }
      onChanges(changeTypes);
   }

private:
   FilePath activeSessionsDir_;
   FilePath recentProjectsDir_;
   FilePath userSettingsDir_;
   FilePath sharedProjectsDir_;
   FilePath recentlyPublishedDir_;
};

FileChangeHandler& fileChangeHandler()
{
   static FileChangeHandler instance;
   return instance;
}

void registerFileMonitor(const FilePath& filePath,
                         bool recursive,
                         core::system::file_monitor::Callbacks cb)
{
   if (!filePath.exists())
      return;

   core::system::file_monitor::registerMonitor(filePath,
                                               recursive,
                                               noFilter,
                                               cb);
}

} // anonymous namespace

std::ostream& operator<<(std::ostream& os, const ChangeType& type)
{
   switch (type)
   {
      case ChangeTypeSessions:
         os << "ChangeTypeSessions";
         break;
      case ChangeTypeSessionStatus:
         os << "ChangeTypeSessionStatus";
         break;
      case ChangeTypeRecentProjects:
         os << "ChangeTypeRecentProjects";
         break;
      case ChangeTypeUserSettings:
         os << "ChangeTypeUserSettings";
         break;
      case ChangeTypeSharedProjects:
         os << "ChangeTypeSharedProjects";
         break;
      case ChangeTypeRecentlyPublished:
         os << "ChangeTypeRecentlyPublished";
         break;
   }

   return os;
}

void monitorChanges(
    boost::function<void(const std::vector<ChangeType>&)> onChanges)
{
   // setup file monitor callbacks
   using namespace boost;
   core::system::file_monitor::Callbacks cb;
   cb.onRegistrationError = bind(core::log::logError, _1, ERROR_LOCATION);
   cb.onMonitoringError = cb.onRegistrationError;
   cb.onFilesChanged = bind(&FileChangeHandler::onFilesChanged,
                            &(fileChangeHandler()),
                            _1,
                            onChanges);

   // register monitoring
   registerFileMonitor(activeSessionsDir(), true, cb);
   registerFileMonitor(recentProjectsDir(), false, cb);
   registerFileMonitor(userSettingsDir(), false, cb);
   registerFileMonitor(sharedProjectsDir(), false, cb);
   registerFileMonitor(recentlyPublishedDir(), false, cb);
}


} // namespace api
} // namespace workspaces
} // namespace session
} // namespace rstudio
