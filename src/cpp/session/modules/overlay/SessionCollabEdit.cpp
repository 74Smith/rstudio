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
#include <boost/algorithm/string.hpp>
#include <boost/foreach.hpp>

#include <sys/types.h>
#include <unistd.h>
#include <limits.h>
#include <fstream>

#include <session/SessionModuleContext.hpp>
#include <session/SessionRoute.hpp>
#include <session/projects/SessionProjects.hpp>

#include <core/system/FileMonitor.hpp>
#include <core/FileSerializer.hpp>
#include <core/FileLock.hpp>
#include <core/system/Process.hpp>
#include <core/system/Crypto.hpp>
#include <core/Exec.hpp>

#include "ProjectUsers.hpp"
#include "DistributedEvents.hpp"

#define kSentryExt ".sentry"
#define kCollabExt ".collab"
#define kSentrySeparator "-"

#define kActiveFilePath "active_file_path"

using namespace rstudio::core;

// Collaborative editing handshake overview
// ----------------------------------------
//
// In order for a collaborative editing session to begin, two client sessions
// must discover that they are both editing the same file, a server must be
// started to coordinate the editing, and both sessions must connect to the
// server. This is how that workflow's implemented here:
//
// 1. The first user (Alice) opens the file. Alice's session writes a
//    sentry file to a location Bob can read to indicate that the file she has
//    open is eligible for collaboration:
//
//    /usr/alice/proj/.Rproj.user/shared/collab/8r90w9jf009wy-1234.sentry
//
//    The first part of the filename is a hash of the file's path.
//
// 2. The second user (Bob) opens Alice's project 'proj', then the file.
//    Bob's session also writes a sentry file. It goes to the same folder as
//    Alice's but includes Bob's process ID:
//
//    /usr/alice/proj/.Rproj.user/shared/collab/8r90w9jf009wy-5678.sentry
//
// 3. Alice's session is notified that there's a new sentry file. Since it
//    matches the hash of a file Alice has open already, Alice's session
//    will start a server to handle the collaborative editing session.
//
// 4. Alice's session uses her source database to populate the initial content
//    of the server; since she's had the file open for some time and Bob's
//    just now opening it, she's more likely to have unsaved content.
//    Her session writes a temporary file containing the data (in JSON) to add
//    to the server.
//
// 5. Alice's session starts a server, supplying the initial JSON data and
//    letting the server know where to drop its sentry file.
//
// 6. When the server has started, it writes a sentry containing the information
//    needed to connect to the collaborative editing server ("filebase"). It's
//    called:
//
//    /usr/alice/proj/.Rproj.user/shared/collab/8r90w9jf009wy.collab
//
//    and its content is server's PID, and the URL to connect to:
//
//    22027,ws://alicehost:9402
//
// 7. Both Alice and Bob's sessions are notified of this new file. Each session
//    emits a client event, which causes their repective clients to connect to
//    the collaborative editing server.
//
// 8. As new users join the session, they find the .collab file and connect to
//    the server as well.
//
// 9. When everyone's browsers have been disconnected from the session for a
//    set period of time, the server automatically shuts down and removes its
//    sentry file.

namespace rstudio {
namespace session {
namespace modules { 
namespace collab {
namespace {

// a map of source database IDs to the active sentries that represent them
std::map<std::string, FilePath> s_activeSentries;

// a map of source database IDs to servers we've started
std::map<std::string, boost::shared_ptr<FilebaseHost> > s_startedServers;

// the process supervisor for all started server processes--we use our own
// rather than the shared supervisor in module_context because the shared
// supervisor terminates all its children when the session ends, and we need
// the filebases to outlive the session that spawned them
core::system::ProcessSupervisor s_serverSupervisor;

// a map of source database IDs to their respective server info sentries
std::map<std::string, FilePath> s_activeServers;

// the file currently active in the client
std::string s_activeFile;

// the directory that hosts all the filesystem state we manage in this module
FilePath collabDir()
{
   return module_context::sharedScratchPath().complete("collab");
}

core::Error sha1FromPath(const std::string& path, std::string* pSha1)
{
   // we generate the name of the sentry file via a SHA2 hash of the
   // document's location on the file system; this provides some privacy and
   // prevents us from having to monitor deeply nested heirarchies for
   // sentry files (the inotify-based file monitoring system doesn't appear to
   // add watches for these reliably), while ensuring that two sessions will
   // both generate the same hash key
   std::string sha1;
   unsigned char key[] = {
      88 , 169, 250, 232, 188, 91 , 154, 97 ,
      64 , 203, 23 , 239, 158, 205, 124 };
   std::vector<unsigned char> keyv(key, key + 15);
   std::vector<unsigned char> s;
   core::Error error = core::system::crypto::HMAC_SHA2(
         module_context::resolveAliasedPath(path).absolutePath(),
         keyv, &s);
   if (error)
      return error;
   error = core::system::crypto::base64Encode(&s[0], s.size(), &sha1);
   if (error)
      return error;

   // the base64 encoding can produce '/' characters; replace them with _ so
   // we don't generate a directory (we never need to reverse this hash)
   boost::replace_all(sha1, "/", "_");
   *pSha1 = sha1;
   return Success();
}

// given a document path, return the location of its sentry file
core::Error sentryFromDoc(const std::string& doc, bool includePid,
                          const std::string& ext, FilePath* pSentry)
{
   std::string sha1;
   Error error = sha1FromPath(doc, &sha1);
   if (error)
      return error;
   *pSentry = collabDir().childPath(
            sha1 +
            (includePid ?
                (kSentrySeparator +
                 boost::lexical_cast<std::string>(
                    core::system::currentProcessId())) :
                "" ) +
            ext);
   return Success();
}

// given a path to a sentry file, return a string containing the portion of
// the filename to treat as the hash
// e.g. "/tmp/rstudio-server/collab/9232990fw90fawef-1234.sentry" =>
//      "9232990fw90fawef"
std::string hashFromSentry(const FilePath& sentryPath)
{
   std::string sentrySha1 = sentryPath.stem();
   size_t sepPos = sentrySha1.find_first_of(kSentrySeparator);
   // use the file stem if there's no separator
   if (sepPos == std::string::npos)
      return sentrySha1;
   return sentrySha1.substr(0, sepPos);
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
      while (parent != collabDir())
      {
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

void enqueueCollabServerStartedEvent(const FilePath& path,
                                     bool master,
                                     bool rejoining,
                                     const std::string& url)
{
   core::json::Object details;
   details["path"] = module_context::createAliasedPath(path);
   details["master"] = master;
   details["rejoining"] = rejoining;
   details["url"] = url;
   details["cursor_color"] = project_users::computeUserColor();
   details["host_node"] = "";

   // in a load-balanced config, we need to know which node to direct users to
   // connect to
   if (module_context::isLoadBalanced())
   {
      SessionRoute route = session::routeFromString(
               core::system::getenv(kRStudioSessionRoute));
      details["host_node"] = route.node;
   }

   ClientEvent evt(client_events::kCollabEditStarted, details);
   module_context::enqueClientEvent(evt);
}

void enqueueCollabServerEndedEvent(const FilePath& path)
{
   core::json::Object details;
   details["path"] = module_context::createAliasedPath(path);
   ClientEvent evt(client_events::kCollabEditEnded, details);
   module_context::enqueClientEvent(evt);
}

void onCollabServerStarted(const std::string& id, const FilePath& initialData,
                           int port)
{
   // clean up the initial data file when the server starts
   initialData.remove();
}

void onCollabServerStartFailed(const std::string& id,
                               const FilePath& initialData,
                               core::Error error)
{
   // clean up the initial data file if the server fails to start
   initialData.remove();
   s_startedServers.erase(id);
   LOG_ERROR(error);
}

void onCollabServerCompleted(const std::string& id)
{
   s_startedServers.erase(id);
}

// write the initial contents of a source document to JSON in the format
// used internally by Firepad
core::Error writeInitialJson(const source_database::SourceDocument& doc,
                             FilePath* pOutput)
{
   // the structure used by Firepad to represent document history is:
   // history/
   //   (revision_id)/
   //     a - user id
   //     o - array of operations that make up revision
   //     t - time revision was made
   //
   // here we construct the document's initial history, which contains just one
   // entry at revision A0, containing an insertion of the whole document's
   // contents from the source database.
   json::Array fileContents;
   fileContents.push_back(doc.contents());

   core::json::Object historyEntry;
   historyEntry["a"] = ""; // user ID (empty)
   historyEntry["o"] = fileContents;
   historyEntry["t"] = 0;  // time history entry was made

   core::json::Object history;
   history["A0"] = historyEntry;

   core::json::Object root;
   root["history"] = history;

   // this bit isn't used by Firepad but by us to sync the file's dirty state
   // across sessions (i.e. when one user saves it everyone's dirty flags
   // should all drop instantly)--since we're the ones generating the content,
   // use the dirty state from our own source database
   root["dirty"] = doc.dirty();

   Error error = FilePath::tempFilePath(pOutput);
   if (error)
      return error;

   // write to the file
   std::ostringstream ss;
   core::json::write(root, ss);
   return core::writeStringToFile(*pOutput, ss.str());
}


void startCollabServer(const std::string& id)
{
   // ensure we're not trying to start a server for a document that already
   // has one active
   std::map<std::string, FilePath>::iterator act = s_activeServers.find(id);
   if (act != s_activeServers.end())
   {
      return;
   }

   // ensure we're not trying to start a server for the same document twice
   // (during server startup, the server is in "started" but not yet "active")
   std::map<std::string, boost::shared_ptr<FilebaseHost> >::iterator it =
         s_startedServers.find(id);
   if (it != s_startedServers.end())
   {
      return;
   }

   // look up the path of the document from the source database
   boost::shared_ptr<source_database::SourceDocument> pDoc(
            new source_database::SourceDocument());
   Error error = source_database::get(id, pDoc);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // create the filename (but not the file) for the collaborative editing
   // sentry
   FilePath collabFilePath;
   error = sentryFromDoc(pDoc->path(), false, kCollabExt, &collabFilePath);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // write the initial content for the collaboration session
   FilePath initialDataPath;
   error = writeInitialJson(*pDoc, &initialDataPath);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // start a new server
   boost::shared_ptr<FilebaseHost> host = boost::make_shared<FilebaseHost>();
   error = host->start(
            collabFilePath.absolutePath(),
            initialDataPath.absolutePath(),
            s_serverSupervisor,
            boost::bind(onCollabServerStarted, id, initialDataPath, _1),
            boost::bind(onCollabServerStartFailed, id, initialDataPath, _1),
            boost::bind(onCollabServerCompleted, id));
   if (error)
   {
      LOG_ERROR(error);
      return;
   }
   s_startedServers[id] = host;
}

void connectCollabServer(const std::string& id, const FilePath& collabFile)
{
   // read the server process ID and connection URL from the file
   std::string contents;
   std::vector<std::string> pieces;

   // ignore if this file doesn't exist
   if (!collabFile.exists())
      return;

   core::Error error = core::readStringFromFile(collabFile, &contents);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // the .collab file is just a CSV with two entries--the process ID of the
   // serer, and the server's connection URL
   boost::algorithm::split(pieces, contents, boost::is_any_of(","));

   // if the file's format didn't match our expectations, try to clean it up
   if (pieces.size() < 2)
   {
      // it's okay if this fails
      collabFile.remove();
      return;
   }

   // test for a live server
   if (!project_users::isSentryFileLive(collabFile))
      return;

   // get the doc from the source database
   boost::shared_ptr<source_database::SourceDocument> pDoc(
            new source_database::SourceDocument());
   error = source_database::get(id, pDoc);
   if (error)
   {
      if (error.code() == boost::system::errc::no_such_file_or_directory)
      {
         // this collab server doesn't connect to a document in our source
         // database; erase the sentry if we had one
         std::map<std::string, FilePath>::iterator it =
               s_activeSentries.find(id);
         if (it != s_activeSentries.end())
         {
            it->second.remove();
            s_activeSentries.erase(it);
         }
         return;
      }
      else
      {
         LOG_ERROR(error);
      }
      return;
   }

   // check to see whether this server is one our session started. if so, then
   // our session is a "master": while sessions are generally fully P2P,
   // the master session is special in that it is the one that initializes the
   // content, so it gets to keep uncommitted changes instead of being asked
   // to discard them in order to join the session.
   std::map<std::string, boost::shared_ptr<FilebaseHost> >::iterator it =
         s_startedServers.find(id);

   // rememeber this server
   s_activeServers[id] = collabFile;

   // emit the client event
   enqueueCollabServerStartedEvent(FilePath(pDoc->path()),
                                   it != s_startedServers.end(),
                                   !pDoc->collabServer().empty(),
                                   pieces[1]);

   // mark the server in the source database. on session resume, this will allow
   // us to distinguish between dirty local edits (which we need to keep) and
   // dirty edits from a collab session (which we can safely "fast-forward" to
   // the current collab view)
   pDoc->setCollabServer(pieces[1]);
   error = source_database::put(pDoc);
   if (error)
   {
      LOG_ERROR(error);
   }
}

void processSentryFile(const std::string& path)
{
   FilePath sentryPath(path);
   std::string sentrySha1 = hashFromSentry(sentryPath);

   // if we can't determine the hash from this sentry's filename, bail out
   if (sentrySha1.empty())
      return;

   // check to see whether we have a sentry for the same file
   for (std::map<std::string, FilePath>::iterator it =
            s_activeSentries.begin();
        it != s_activeSentries.end();
        it++)
   {
      // not the same file
      if (hashFromSentry(it->second) != sentrySha1)
         continue;

      if (sentryPath.extensionLowerCase() == kSentryExt &&
          it->second != sentryPath)
      {
         // if this isn't our own sentry, but the hashes match, start a
         // server
         startCollabServer(it->first);
      }
      else if (sentryPath.extensionLowerCase() == kCollabExt)
      {
         // if this is a collaboration file sentry, connect to it
         connectCollabServer(it->first, sentryPath);
      }
   }
}

void onUpdateDocument(boost::shared_ptr<source_database::SourceDocument> pDoc)
{
   // ignore documents that don't have a filesystem location
   std::string path = pDoc->path();
   if (path.empty())
      return;

   // ignore if we don't have a project
   if (!projects::projectContext().hasProject())
      return;

   // ignore files that aren't inside the project directory
   if (!module_context::resolveAliasedPath(path)
         .isWithin(projects::projectContext().directory()))
       return;

   // ignore documents for which we already have an active sentry
   if (s_activeSentries.find(pDoc->id()) != s_activeSentries.end())
      return;

   // ensure the sentry directory exists
   FilePath sentryPath;
   Error error = sentryFromDoc(path, true, kSentryExt, &sentryPath);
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

   // create the sentry file itself with empty content
   std::ofstream(sentryPath.absolutePath().c_str(), std::ios::out);

   // add to the list of known active sentries
   s_activeSentries[pDoc->id()] = sentryPath;

   // if the doc isn't connected to a server already, check to see if there's a
   // collab server running for this document that we can connect to
   if (pDoc->collabServer().empty())
   {
      FilePath collabPath;
      error = sentryFromDoc(pDoc->path(), false, kCollabExt, &collabPath);
      if (error)
      {
         // not fatal--we can still write our own sentry below (and we need to,
         // so someone else can start a collab session if needed)
         LOG_ERROR(error);
      }
      else if (collabPath.exists())
      {
         // there's a server running--verify the hash and fire a client event to
         // connect to it
         processSentryFile(collabPath.absolutePath());
      }
   }
}

void onFileMonitorRegistered(core::system::file_monitor::Handle,
                             const tree<core::FileInfo>& files)
{
   // on session init, reconnect to any running collaboration servers for files
   // open in the session--this includes both re-establishment for connections
   // that were previously open (for e.g. session resume/restart) as we as
   // the creation of new connections for files that other users are currently
   // editing together
   for (tree<core::FileInfo>::iterator it = files.begin();
        it != files.end();
        it++)
   {
      FilePath filePath(it->absolutePath());
      if (filePath.extensionLowerCase() == kCollabExt)
      {
         processSentryFile(it->absolutePath());
      }
   }

   // if the session was suspended while collab editing was active for a doc but
   // the editing ended while the session was asleep, we need clean up the
   // reference to the session in the source database.
   std::vector<boost::shared_ptr<source_database::SourceDocument> > docs;
   Error error = source_database::list(&docs);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   BOOST_FOREACH(boost::shared_ptr<source_database::SourceDocument>& pDoc, docs)
   {
      // does this doc think it's connected to a server?
      if (!pDoc->collabServer().empty())
      {
         // do we know if it's _actually_ connected?
         std::map<std::string, FilePath>::iterator it = s_activeServers.find(
                  pDoc->id());

         // it's not connected, so have the doc forget the server
         if (it == s_activeServers.end())
         {
            pDoc->setCollabServer("");
            error = source_database::put(pDoc);
            if (error)
            {
               LOG_ERROR(error);
            }
         }
      }
   }
}

void onSentryFilesChanged(
      const std::vector<core::system::FileChangeEvent>& changeEvents)
{
   for (unsigned i = 0; i < changeEvents.size(); i++)
   {
      if (changeEvents[i].type() == core::system::FileChangeEvent::FileAdded)
      {
         // process added sentries
         processSentryFile(changeEvents[i].fileInfo().absolutePath());
      }
      else if (changeEvents[i].type() ==
               core::system::FileChangeEvent::FileRemoved)
      {
         FilePath sentryPath(changeEvents[i].fileInfo().absolutePath());
         if (sentryPath.extensionLowerCase() == kCollabExt)
         {
            // the server process automatically cleans up its sentry when it
            // exits; when it does this, tell the client to clean up any
            // state it had bound to this server
            for (std::map<std::string, FilePath>::iterator it =
                    s_activeServers.begin();
                 it != s_activeServers.end();
                 it++)
            {
               if (it->second == sentryPath)
               {
                  // look up the document in the source database--no big deal
                  // if we don't find it (it means the doc has already been
                  // closed)
                  boost::shared_ptr<source_database::SourceDocument> pDoc(
                           new source_database::SourceDocument());
                  Error error = source_database::get(it->first, pDoc);
                  if (!error)
                  {
                     enqueueCollabServerEndedEvent(FilePath(pDoc->path()));
                     pDoc->setCollabServer("");
                     error = source_database::put(pDoc);
                     if (error)
                     {
                        LOG_ERROR(error);
                     }
                  }

                  // forget our knowledge of this server process
                  s_activeServers.erase(it);
                  break;
               }
            }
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
   return filePath.extensionLowerCase() == kSentryExt ||
          filePath.extensionLowerCase() == kCollabExt;
}

void onClientInit()
{
   // when the client initializes, pump collab session init events for any
   // of its documents that currently have sessions open
   for (std::map<std::string, FilePath>::iterator it = s_activeServers.begin();
        it != s_activeServers.end();
        it++)
   {
      if (it->second.exists())
      {
         connectCollabServer(it->first, it->second);
      }
      else
      {
         s_activeServers.erase(it);
      }
   }
}

void onBackgroundProcessing(bool)
{
   s_serverSupervisor.poll();
}

void onDistributedEvent(const DistributedEvent& event)
{
   if (event.type() != DistEvtActiveFileChanged)
      return;

   json::Object evtData = event.data();
   std::cerr << "got active file " << evtData[kActiveFilePath].get_str() <<
                " (mine is " << s_activeFile << ")" << std::endl;
}

} // anonymous namespace

void setCurrentlyEditing(const std::string& path)
{
   // remember this path as our active file
   s_activeFile = path;

   // let other sessions in this project know which file we're editing
   json::Object evt;
   evt[kActiveFilePath] =  path;
   distributed_events::emitDistributedProjectEvent(
            DistributedEvent(DistEvtActiveFileChanged, evt));
}

Error initialize()
{
   using boost::bind;
   using namespace session::module_context;

   // listen for suspend/resume/shutdown
   module_context::events().onShutdown.connect(onShutdown);
   module_context::events().onClientInit.connect(onClientInit);
   module_context::events().onBackgroundProcessing.connect(
            onBackgroundProcessing);
   module_context::events().onDistributedEvent.connect(onDistributedEvent);

   // listen for changes to the source database
   source_database::events().onDocUpdated.connect(bind(onUpdateDocument, _1));
   source_database::events().onDocRemoved.connect(bind(onCloseDocument, _1));
   source_database::events().onRemoveAll.connect(onCloseAllDocuments);

   // create the directory hosting collaborative edit sessions, if it doesn't
   // yet exist
   Error error = collabDir().ensureDirectory();
   if (error)
   {
      LOG_ERROR(error);
      LOG_ERROR_MESSAGE("Could not create "  + collabDir().absolutePath() +
                        "; collaborative editing sessions will not be "
                        "initiated.");
   }
   else
   {
      // listen for changes to the filesystem in the collab temp folder
      core::system::file_monitor::Callbacks cb;
      cb.onRegistered = onFileMonitorRegistered;
      cb.onRegistrationError =  boost::bind(core::log::logError, _1,
                                            ERROR_LOCATION);
      cb.onFilesChanged = onSentryFilesChanged;
      cb.onMonitoringError = boost::bind(core::log::logError, _1,
                                         ERROR_LOCATION);
      core::system::file_monitor::registerMonitor(collabDir(), true,
                                                  sentryFilter, cb);
   }

   return Success();
}

} // namespace collab
} // namespace modules
} // namespace session
} // namespace rstudio
