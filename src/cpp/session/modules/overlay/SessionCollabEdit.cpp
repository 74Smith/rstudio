/*
 * SessionCollabEdit.cpp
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

#include "SessionCollabEdit.hpp"
#include "FilebaseHost.hpp"

#include <boost/filesystem.hpp>
#include <sys/types.h>
#include <unistd.h>
#include <limits.h>

#include <session/SessionModuleContext.hpp>
#include <core/system/FileMonitor.hpp>
#include <core/system/Process.hpp>
#include <core/system/Crypto.hpp>

#define TMP_COLLAB_DIR "/tmp/rstudio-server/collab"
#define SENTRY_EXT ".sentry"
#define SENTRY_SEPARATOR "-"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules { 
namespace collab {
namespace {

// a map of source database IDs to the active sentries that represent them
std::map<std::string, FilePath> s_activeSentries;

// a map of source database IDs to running collaboration processes
std::map<std::string, boost::shared_ptr<FilebaseHost> > s_activeServers;

// given a document path, return the location of its sentry file
core::Error sentryFromDoc(FilePath doc, FilePath* pSentry)
{
   // we generate the name of the sentry file via a SHA1 hash of the
   // document's location on the file system; this provides some privacy and
   // prevents us from having to monitor deeply nested heirarchies for
   // sentry files (the inotify-based file monitoring system doesn't appear to
   // add watches for these reliably)
   std::string sha1;
   unsigned char key[] = {
      88 , 169, 250, 232, 188, 91 , 154, 97 ,
      64 , 203, 23 , 239, 158, 205, 124 };
   std::vector<unsigned char> keyv(key, key + 15);
   std::vector<unsigned char> s;
   core::Error error = core::system::crypto::HMAC_SHA1(
         module_context::resolveAliasedPath(doc.absolutePath()).absolutePath(),
         keyv, &s);
   if (error)
      return error;
   error = core::system::crypto::base64Encode(&s[0], s.size(), &sha1);
   if (error)
      return error;

   // the base64 encoding can produce '/' characters; replace them with _ so
   // we don't generate a directory (we never need to reverse this hash)
   boost::replace_all(sha1, "/", "_");

   *pSentry = FilePath(TMP_COLLAB_DIR).childPath(
            sha1 + SENTRY_SEPARATOR +
            boost::lexical_cast<std::string>(core::system::currentProcessId()) +
            SENTRY_EXT);
   return Success();
}

std::string hashFromSentry(FilePath sentryPath)
{
   std::string sentrySha1 = sentryPath.stem();
   size_t sepPos = sentrySha1.find_first_of(SENTRY_SEPARATOR);
   if (sepPos == std::string::npos)
      return std::string();
   return sentrySha1.substr(0, sepPos);
}

void onUpdateDocument(boost::shared_ptr<source_database::SourceDocument> pDoc)
{
   // ignore documents that don't have a filesystem location
   std::string path = pDoc->path();
   if (path.empty())
      return;

   // ignore documents for which we already have an active sentry
   if (s_activeSentries.find(pDoc->id()) != s_activeSentries.end())
      return;

   // consider: we should check the file's permissions, and avoid creating a
   // collaborative editing sentry for a file that others don't have permission
   // to read

   // ensure the sentry directory exists (TODO: probably need to ensure this
   // creates sufficiently permissive access bits)
   FilePath sentryPath;
   Error error = sentryFromDoc(FilePath(path), &sentryPath);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }
   error = sentryPath.parent().ensureDirectory();
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // create the sentry itself with trivial content
   boost::shared_ptr<std::ostream> pStream;
   error = sentryPath.open_w(&pStream);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }
   *pStream << std::endl;

   // add to the list of known active sentries
   s_activeSentries[pDoc->id()] = sentryPath;
}

void onCloseDocument(const std::string& id)
{
   // clean up the sentry if we have one
   std::map<std::string, FilePath>::iterator it = s_activeSentries.find(id);
   if (it != s_activeSentries.end())
   {
      // remove the sentry
      it->second.remove();

      // remove any parent directories that are now empty, up to the collab
      // directory itself
      FilePath parent = it->second.parent();
      std::vector<FilePath> children;
      Error err;
      while (parent.absolutePath() != TMP_COLLAB_DIR) {
         err = parent.children(&children);
         if (err)
         {
            LOG_ERROR(err);
            break;
         }
         // if this directory no longer has files, remove it and proceed up
         // one level; otherwise, stop now
         if (children.size() == 0)
         {
            parent.remove();
            parent = parent.parent();
         }
         else
            break;
      }

      s_activeSentries.erase(it);
   }
}

void onCloseAllDocuments()
{
   // remove any remaining invalidated sentries
   for (std::map<std::string, FilePath>::iterator it = s_activeSentries.begin();
        it != s_activeSentries.end();
        it++)
   {
      onCloseDocument(it->first);
   }
}

void onCollabServerStarted(const std::string& id, int port)
{
   // TODO: write "server started" sentry and emit client event for client
   // to connect
}

void onCollabServerStartFailed(const std::string& id, core::Error error)
{
   LOG_ERROR(error);
}

void startCollabServer(const std::string& id)
{
   boost::shared_ptr<FilebaseHost> host = boost::make_shared<FilebaseHost>();
   Error error = host->start(
            boost::bind(onCollabServerStarted, id, _1),
            boost::bind(onCollabServerStartFailed, id, _1));
   if (error)
   {
      LOG_ERROR(error);
   }
}

void onSentryFilesChanged(
      const std::vector<core::system::FileChangeEvent>& changeEvents)
{
   for (unsigned i = 0; i < changeEvents.size(); i++)
   {
      // we're just looking for added sentries right now
      if (changeEvents[i].type() != core::system::FileChangeEvent::FileAdded)
         continue;

      FilePath sentryPath(changeEvents[i].fileInfo().absolutePath());
      std::string sentrySha1 = hashFromSentry(sentryPath);

      // if we can't determine the hash from this sentry's filename, bail out
      if (sentrySha1.empty())
         continue;

      // check to see whether we have a sentry for the same file
      for (std::map<std::string, FilePath>::iterator it = s_activeSentries.begin();
           it != s_activeSentries.end();
           it++)
      {
         // if this isn't our own sentry, but the hashes match, start a server
         if (it->second != sentryPath &&
             hashFromSentry(it->second) == sentrySha1)
         {
            startCollabServer(it->first);
         }
      }
   }
}

void onShutdown(bool)
{
   onCloseAllDocuments();
}

bool sentryFilter(const core::FileInfo& fileInfo)
{
   FilePath filePath(fileInfo.absolutePath());
   return filePath.extensionLowerCase() == SENTRY_EXT;
}

} // anonymous namespace

Error initialize()
{
   using namespace session::module_context;

   // listen for suspend/resume/shutdown
   module_context::events().onShutdown.connect(onShutdown);

   // listen for changes to the source database
   source_database::events().onDocUpdated.connect(bind(onUpdateDocument, _1));
   source_database::events().onDocRemoved.connect(bind(onCloseDocument, _1));
   source_database::events().onRemoveAll.connect(onCloseAllDocuments);

   // create the directory hosting collaborative edit sessions, if it doesn't
   // yet exist
   FilePath tmpCollabDir(TMP_COLLAB_DIR);
   Error error = tmpCollabDir.ensureDirectory();
   if (error)
   {
      LOG_ERROR(error);
      LOG_ERROR_MESSAGE("Could not create "  TMP_COLLAB_DIR "; collaborative "
                        "editing sessions will not be initiated.");
   }
   else
   {
      // listen for changes to the filesystem in the collab temp folder
      core::system::file_monitor::Callbacks cb;
      cb.onRegistrationError =  boost::bind(core::log::logError, _1,
                                            ERROR_LOCATION);
      cb.onFilesChanged = onSentryFilesChanged;
      cb.onMonitoringError = boost::bind(core::log::logError, _1,
                                         ERROR_LOCATION);
      core::system::file_monitor::registerMonitor(tmpCollabDir, true,
                                                  sentryFilter, cb);
   }

   return Success();
}

} // namespace collab
} // namespace modules
} // namespace session
} // namespace rstudio
