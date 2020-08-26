/*
 * SessionCollabEdit.cpp
 *
 * Copyright (C) 2020 by RStudio, PBC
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
#include "SessionCollabNotebook.hpp"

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
#include <session/SessionSourceDatabase.hpp>
#include <session/SessionDistributedEvents.hpp>
#include <session/SessionPersistentState.hpp>
#include <session/SessionOptionsOverlay.hpp>

#include <core/DistributedEvents.hpp>
#include <server_core/UrlPorts.hpp>
#include <server_core/collab/FilebaseHost.hpp>
#include <core/FileSerializer.hpp>
#include <core/FileLock.hpp>
#include <core/system/Process.hpp>
#include <core/system/Crypto.hpp>
#include <core/system/PosixNfs.hpp>
#include <core/Exec.hpp>

#include "ProjectUsers.hpp"

#define kCollabExt ".collab"
#define kSentrySeparator "-"

#define kActiveFileId  "active_file_id"
#define kInitialData   "initial_data"
#define kSourceFile    "source_file"
#define kWriteTime     "write_time"
#define kUpdateTime    "update_time"
#define kHostNode      "host_node"
#define kHostPort      "host_port"

using namespace rstudio::core;
using namespace rstudio::server_core;

// Collaborative editing handshake overview
// ----------------------------------------
//
// In order for a collaborative editing session to begin, two client sessions
// must discover that they are both editing the same file, a server must be
// started to coordinate the editing, and both sessions must connect to the
// server. This is how that workflow's implemented here:
//
// 1. The first user (Alice) opens the file.
//
// 2. The second user (Bob) opens Alice's project 'proj', then the file.
//    Bob's session broadcasts an event to all of the other active sessions
//    letting them know he's opened a file. This event includes the time that
//    Bob last changed the file (even if that change is unsaved).
//
// 3. Alice's session receives the event. In this case, Alice has a more recent
//    change to the file, so her session will be used to populate the
//    collaborative editing session. (If Bob's change were more recent, Alice's
//    session would ask Bob's to start the server instead.)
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
// 6. Alice's session fires a distributed event notifying other users that the
//    collaborative session has started.
//
// 7. Bob's session receives the event and fires a corresponding event to his
//    client. Both Alice and Bob's clients connect to the session.
//
// 8. As new users join, they broadcast their current files (as in 3). Bob and
//    Alice both receive these broadcasts and send connection information for
//    the collab server.
//
// 9. When everyone's browsers have been disconnected from the session for a
//    set period of time, the server automatically shuts down and removes its
//    sentry file.

namespace rstudio {
namespace session {
namespace modules { 
namespace collab {
namespace {

// a class to represent connection information for a collaborative editing
// server
class CollabServer
{
public:
   CollabServer()
   {
   }

   CollabServer(const std::string& port,
                const std::string& node,
                const std::string& sourceFile) :
      hostPort(port),
      hostNode(node),
      sourceFile(sourceFile)
   {
   }

   static Error fromJson(const json::Object& obj, CollabServer* pServer)
   {
      std::string port, node, file;
      Error error = json::readObject(obj, kHostPort,   port,
                                          kHostNode,   node,
                                          kSourceFile, file);
      if (error)
         return error;
      *pServer = CollabServer(port, node, file);
      return Success();
   }

   json::Object toJson() const
   {
      json::Object obj;
      obj[kHostPort]   = hostPort;
      obj[kHostNode]   = hostNode;
      obj[kSourceFile] = sourceFile;
      return obj;
   }

   std::string hostPort;
   std::string hostNode;
   std::string sourceFile;
};

// a map of source database IDs to servers we've started
std::map<std::string, boost::shared_ptr<::collab::FilebaseHost> > s_startedServers;

// the process supervisor for all started server processes--we use our own
// rather than the shared supervisor in module_context because the shared
// supervisor terminates all its children when the session ends, and we need
// the filebases to outlive the session that spawned them
core::system::ProcessSupervisor s_serverSupervisor;

// a map of source database IDs to their respective server info
typedef std::map<std::string, CollabServer> ActiveServers;
ActiveServers s_activeServers;

// the file currently active in the client, and its source database ID
core::FilePath s_activeFile;
std::string s_activeFileId;

// safely retrieves the source document corresponding to current doc id; takes
// care of recovery/logging and returns the doc in pDocOut if successful
void safeGetCurrentSourceDoc(
      boost::shared_ptr<source_database::SourceDocument> *pDocOut)
{
   // do nothing if no active document
   if (s_activeFileId.empty())
      return;

   // attempt retrieve from source database
   boost::shared_ptr<source_database::SourceDocument> pDoc(
            new source_database::SourceDocument());
   Error error = source_database::get(s_activeFileId, pDoc);
   if (error && error.getCode() == boost::system::errc::no_such_file_or_directory)
   {
      // this is a recoverable sync state (we don't have the doc any more) 
      s_activeFileId = "";
      s_activeFile = FilePath();
   }
   else if (error)
   {
      // some other error -- log it and continue
      LOG_ERROR(error);
   }
   else
   {
      // return doc
      *pDocOut = pDoc;
   }
}

void enqueueCollabServerStartedEvent(const FilePath& path,
                                     std::string id,
                                     bool master,
                                     bool rejoining,
                                     CollabServer server)
{
   bool collabServer = session::options().getBoolOverlayOption(kSessionCollabServer);
   core::json::Object details;
   details["path"] = module_context::createAliasedPath(path);
   details["id"] = id;
   details["master"] = master;
   details["rejoining"] = rejoining;
   details["url"] = server_core::transformPort(
         persistentState().portToken(),
         safe_convert::stringTo<int>(server.hostPort, 0),
         collabServer);
   details["cursor_color"] = project_users::computeUserColor();
   details["host_node"] = server.hostNode;

   ClientEvent evt(client_events::kCollabEditStarted, details);
   module_context::enqueClientEvent(evt);
}

void connectCollabServer(CollabServer server)
{
   // get the doc from the source database
   boost::shared_ptr<source_database::SourceDocument> pDoc;
   safeGetCurrentSourceDoc(&pDoc);
   if (!pDoc) 
      return;

   std::string id = s_activeFileId;

   // check to see whether this server is one our session started. if so, then
   // our session is a "master": while sessions are generally fully P2P,
   // the master session is special in that it is the one that initializes the
   // content, so it gets to keep uncommitted changes instead of being asked
   // to discard them in order to join the session.
   std::map<std::string, boost::shared_ptr<::collab::FilebaseHost> >::iterator it =
         s_startedServers.find(id);

   // rememeber this server
   s_activeServers[id] = server;

   // emit the client event
   enqueueCollabServerStartedEvent(FilePath(pDoc->path()),
                                   id,
                                   it != s_startedServers.end(),
                                   !pDoc->collabServer().empty(),
                                   server);

   // mark the server in the source database. on session resume, this will allow
   // us to distinguish between dirty local edits (which we need to keep) and
   // dirty edits from a collab session (which we can safely "fast-forward" to
   // the current collab view)
   pDoc->setCollabServer(server.hostPort);
   Error error = source_database::put(pDoc);
   if (error)
   {
      LOG_ERROR(error);
   }
}

void onCollabServer(CollabServer& server);
void onCollabServerStarted(const FilePath& sourceFile,
                           const FilePath& initialData, int port)
{
   // clean up the initial data file when the server starts
   Error error = initialData.remove();
   if (error)
      LOG_ERROR(error);

   std::string hostPort = safe_convert::numberToString(port);
   std::string hostNode;

   if (module_context::isLoadBalanced())
   {
      SessionRoute route = session::routeFromString(
               core::system::getenv(kRStudioSessionRoute));
      hostNode = route.node;
   }

   // connect to the server ourselves
   CollabServer server(hostPort, hostNode, sourceFile.getAbsolutePath());
   onCollabServer(server);
}

void onCollabServer(CollabServer& server)
{
   connectCollabServer(server);

   emitDistributedProjectEvent(DistributedEvent(DistEvtCollabStarted,
                                                server.toJson(),
                                                module_context::activeSession().id()));
}

void removeStartedServer(const std::string& activeFileId);
void onCollabServerStartFailed(const std::string& id,
                               const FilePath& initialData,
                               core::Error error)
{
   // clean up the initial data file if the server fails to start
   initialData.remove();

   LOG_ERROR(error);
   removeStartedServer(id);
}

void removeStartedServer(const std::string& activeFileId)
{
   s_startedServers.erase(activeFileId);
}

void enqueueCollabServerEndedEvent(const FilePath& path)
{
   core::json::Object details;
   details["path"] = module_context::createAliasedPath(path);
   ClientEvent evt(client_events::kCollabEditEnded, details);
   module_context::enqueClientEvent(evt);
}

void onCollabServerCompleted(const std::string& id)
{
   removeStartedServer(id);

   // if we know the path for this file, let other sessions know that the collab
   // session for this file is over
   core::FilePath path;
   Error error = source_database::getPath(id, &path);
   if (!error)
   {
      json::Object evt;
      evt[kSourceFile] = path.getAbsolutePath();
      emitDistributedProjectEvent(DistributedEvent(DistEvtCollabEnded,
                                                   evt,
                                                   module_context::activeSession().id()));
      // let client know
      enqueueCollabServerEndedEvent(path);
   }
}

// write the initial contents of a source document to JSON in the format
// used internally by Firepad
core::Error writeInitialJson(const source_database::SourceDocument& doc,
                             FilePath* pOutput)
{
   Error error;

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
   fileContents.push_back(json::Value(doc.contents()));

   core::json::Object historyEntry;
   historyEntry["a"] = ""; // user ID (empty)
   historyEntry["o"] = fileContents;
   historyEntry["t"] = 0;  // time history entry was made

   core::json::Object history;
   history["A0"] = historyEntry;

   core::json::Object root;
   root["history"] = history;

   // keeps track of the last revision that was committed to disk by any
   // user--if the doc is not dirty, it's the current revision, otherwise, 
   // use a placeholder so the doc appears dirty
   root["saved_revision"]  = doc.dirty() ? "" : "A0";
   root["saving_revision"] = "";

   // keeps track of the last known save times
   root["current_write_time"]  = static_cast<boost::int64_t>(
         doc.lastKnownWriteTime());
   root["previous_write_time"] = static_cast<boost::int64_t>(
         doc.lastKnownWriteTime());

   // also used by us to track user-initiated saves
   root["crc32"] = doc.hash();

   // augment with notebook-specific properties
   if (doc.isRMarkdownDocument())
   {
      error = notebook::amendNotebookCollabProps(doc.id(), &root);
      if (error) 
         LOG_ERROR(error);
   }

   if (!session::options().getBoolOverlayOption(kSessionCollabServer))
   {
      error = FilePath::tempFilePath(*pOutput);
   }
   else
   {
      error = FilePath::uniqueFilePath(options().getOverlayOption(kSessionSharedStoragePath), *pOutput);
   }
   if (error)
      return error;

   // write to the file
   std::ostringstream ss;
   root.write(ss);
   return core::writeStringToFile(*pOutput, ss.str());
}

void addStartedServer(const std::string& activeFileId,
                      boost::shared_ptr<::collab::FilebaseHost> host = boost::make_shared<::collab::FilebaseHost>());
void startCollabServer()
{
   const std::string& id = s_activeFileId;

   // ensure we're not trying to start a server for a document that already
   // has one active
   ActiveServers::iterator act = s_activeServers.find(s_activeFileId);
   if (act != s_activeServers.end())
   {
      return;
   }

   // ensure we're not trying to start a server for the same document twice
   // (during server startup, the server is in "started" but not yet "active")
   std::map<std::string, boost::shared_ptr<::collab::FilebaseHost> >::iterator it =
         s_startedServers.find(s_activeFileId);
   if (it != s_startedServers.end())
   {
      return;
   }

   // look up the path of the document from the source database
   boost::shared_ptr<source_database::SourceDocument> pDoc;
   safeGetCurrentSourceDoc(&pDoc);
   if (!pDoc)
      return;

   // write the initial content for the collaboration session
   FilePath initialDataPath;
   Error error = writeInitialJson(*pDoc, &initialDataPath);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   FilePath sourceFilePath = module_context::resolveAliasedPath(pDoc->path());

   if (!session::options().getBoolOverlayOption(kSessionCollabServer))
   {
      ::collab::SupervisedRunner runner = [](const std::string& executable,
                                             const std::vector<std::string>& args,
                                             const core::system::ProcessOptions& options,
                                             const core::system::ProcessCallbacks& cb)
      {
         return s_serverSupervisor.runProgram(executable, args, options, cb);
      };
      // start a new server
      boost::shared_ptr<::collab::FilebaseHost> host = boost::make_shared<::collab::FilebaseHost>();
      error = host->start(
               session::options().getOverlayOption(kFilebasePath),
               initialDataPath.getAbsolutePath(),
               runner,
               boost::bind(onCollabServerStarted, sourceFilePath,
                           initialDataPath, _1),
               boost::bind(onCollabServerStartFailed, id, initialDataPath, _1),
               boost::bind(onCollabServerCompleted, id));
      if (error)
      {
         LOG_ERROR(error);
         return;
      }
      addStartedServer(s_activeFileId, host);
   }
   else
   {
      // give the server user access to the file
      initialDataPath.changeFileMode(FileMode::ALL_READ_WRITE);

      json::Object evt;
      evt[kSourceFile] = sourceFilePath.getAbsolutePath();
      evt[kInitialData] = initialDataPath.getAbsolutePath();
      evt[kActiveFileId] = id;
      if (module_context::isLoadBalanced())
      {
         SessionRoute route = session::routeFromString(core::system::getenv(kRStudioSessionRoute));
         evt[kHostNode] = route.node;
      }
      DistributedEvent distEvt(DistEvtServerCollabStartRequested, evt, module_context::activeSession().id());
      emitDistributedEvent(kDistEvtTargetServer, kDistEvtTargetSession, distEvt);
   }
}

void addStartedServer(const std::string& activeFileId,
                      boost::shared_ptr<::collab::FilebaseHost> host)
{
   s_startedServers[activeFileId] = host;
}

void onDeferredInit(bool)
{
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
         ActiveServers::iterator it = s_activeServers.find(pDoc->id());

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

void onBackgroundProcessing(bool)
{
   s_serverSupervisor.poll();
}

void onSourceFileMatched(const DistributedEvent& event)
{
   // extract last modified time from event
   const json::Object& eventData = event.data();
   json::Object::Iterator it = eventData.find(kUpdateTime);
   if (it == event.data().end() || (*it).getValue().getType() != json::Type::INTEGER)
      return;
   std::time_t updateTime = (*it).getValue().getInt64();

   // extract last modified time from our own source db
   boost::shared_ptr<source_database::SourceDocument> pDoc;
   safeGetCurrentSourceDoc(&pDoc);
   if (!pDoc)
      return;

   // compare the values
   if (static_cast<std::time_t>(updateTime) < pDoc->lastContentUpdate())
   {
      // we have a more recent change to the document; start the collab server
      // ourselves
      startCollabServer();
   }
   else
   {
      // the other session has a more recent change to the document; ask it to
      // start the collab server
      json::Object evt;
      evt[kSourceFile] = s_activeFile.getAbsolutePath();
      evt[kUpdateTime] = static_cast<boost::int64_t>(pDoc->lastContentUpdate());
      emitDistributedSessionEvent(event.origin(), DistributedEvent(DistEvtCollabStartRequested,
                                                                   evt,
                                                                   module_context::activeSession().id()));
   }
}

bool removeServerForDoc(const std::string& id);
void onDistributedEvent(const DistributedEvent& event)
{
   bool serverCollab = session::options().getBoolOverlayOption(kSessionCollabServer);

   // filter for events we're concerned with
   if (!(event.type() == DistEvtActiveFileChanged ||
         event.type() == DistEvtCollabStarted ||
         event.type() == DistEvtCollabStartRequested ||
         event.type() == DistEvtCollabEnded ||
         event.type() == DistEvtFileSaved))
   {
      if (!serverCollab)
         return;

      if (!(event.type() == DistEvtServerCollabStarted ||
            event.type() == DistEvtServerCollabFailed ||
            event.type() == DistEvtServerCollabEnded))
      {
         return;
      }
   }

   if (serverCollab)
   {
      // extract the file id with which the event is associated
      std::string activeFileId;
      if (event.type() == DistEvtServerCollabStarted ||
          event.type() == DistEvtServerCollabFailed ||
          event.type() == DistEvtServerCollabEnded)
      {
         Error error = json::readObject(event.data(),
                                        kActiveFileId, activeFileId);
         if (error)
         {
            LOG_ERROR(error);
            return;
         }
      }

      if (event.type() == DistEvtServerCollabStarted)
      {
         std::string initialDataPath;
         Error error = json::readObject(event.data(),
                                        kInitialData, initialDataPath);
         if (error)
         {
            LOG_ERROR(error);
            return;
         }
         // clean up the initial data file when the server starts
         FilePath initialData(initialDataPath);
         error = initialData.remove();
         if (error)
            LOG_ERROR(error);

         CollabServer server;
         error = CollabServer::fromJson(event.data(), &server);
         if (error)
         {
            LOG_ERROR(error);
            return;
         }
         onCollabServer(server);
         addStartedServer(activeFileId);
      }
      else if (event.type() == DistEvtServerCollabFailed)
      {
         std::string initialDataPath;
         Error error = json::readObject(event.data(),
                                        kInitialData, initialDataPath);
         if (error)
         {
            LOG_ERROR(error);
            return;
         }
         // clean up the initial data file if the server fails to start
         FilePath initialData(initialDataPath);
         error = initialData.remove();
         if (error)
            LOG_ERROR(error);

         removeStartedServer(activeFileId);
      }
      else if (event.type() == DistEvtServerCollabEnded)
      {
         removeServerForDoc(activeFileId);
         onCollabServerCompleted(activeFileId);
      }
      else
      {
         // flag not handled
         activeFileId.clear();
      }

      if (!activeFileId.empty())
         return;
   }

   // extract the file with which the event is associated
   std::string sourceFile;
   Error error = json::readObject(event.data(),
                                  kSourceFile, sourceFile);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   if (event.type() == DistEvtActiveFileChanged)
   {
      // look for an active server with this source file and report it if so
      BOOST_FOREACH(const ActiveServers::value_type& it, s_activeServers)
      {
         if (it.second.sourceFile == sourceFile)
         {
            // we found an active server--send an event to the originating
            // session
            emitDistributedSessionEvent(event.origin(), DistributedEvent(DistEvtCollabStarted,
                                                                         it.second.toJson(),
                                                                         module_context::activeSession().id()));

            // no further work to do
            return;
         }
      }
      if (sourceFile == s_activeFile.getAbsolutePath())
      {
         onSourceFileMatched(event);
      }
   }
   else if (event.type() == DistEvtCollabStarted &&
            sourceFile == s_activeFile.getAbsolutePath())
   {
      // check to see whether we already know about a server for this source
      // document (ignore if so)
      if (s_activeServers.find(s_activeFileId) != s_activeServers.end())
         return;

      // extract the server connection details from JSON
      CollabServer server;
      error = CollabServer::fromJson(event.data(), &server);
      if (error)
      {
         LOG_ERROR(error);
      }
      else
      {
         connectCollabServer(server);
      }
   }
   else if (event.type() == DistEvtCollabStartRequested &&
            sourceFile == s_activeFile.getAbsolutePath())
   {
      // this event is emitted by another session when it wants us to start a
      // collaborative session, so do so
      startCollabServer();
   }
   else if (event.type() == DistEvtFileSaved)
   {
      // when another user saves the file in a collab session, we need to mark
      // it clean in our own source database, and update the write time so we
      // don't treat the other user's save as an external edit
      boost::shared_ptr<source_database::SourceDocument> pDoc;
      safeGetCurrentSourceDoc(&pDoc); 
      if (!pDoc)
         return;

      // because of NFS file attribute caching we may not be able to get the
      // most recent update time, so pull it from the event and update the
      // source doc if it doesn't already have the correct time
      json::Object::Iterator it = event.data().find(kWriteTime);
      if (it != event.data().end() && 
          (*it).getValue().getType() == json::Type::INTEGER &&
          (*it).getValue().getInt64() != pDoc->lastKnownWriteTime())
      {
         pDoc->setLastKnownWriteTime((*it).getValue().getInt64());
         pDoc->setDirty(false);
         error = source_database::put(pDoc);
         if (error)
            LOG_ERROR(error);
      }
      // let client know the file changed (for triggering VCS refresh, etc.)
      module_context::enqueFileChangedEvent(core::system::FileChangeEvent(
               core::system::FileChangeEvent::FileModified, 
               FileInfo(FilePath(sourceFile))));
   }
   else if (event.type() == DistEvtCollabEnded)
   {
      // if the server was for one of our own docs, mark it as such
      for (ActiveServers::iterator it = s_activeServers.begin();
           it != s_activeServers.end(); 
           it++) 
      {
         if (it->second.sourceFile == sourceFile)
         {
            s_activeServers.erase(it);
            break;
         }
      }

      // let client know
      enqueueCollabServerEndedEvent(FilePath(sourceFile));
   }

}

void removeSourceDoc(const std::string& id);
bool removeServerForDoc(const std::string& id)
{
   // erase our knowledge of this server once it's disconnected
   ActiveServers::iterator it = s_activeServers.find(id);
   if (it != s_activeServers.end())
   {
      s_activeServers.erase(it);
      return true;
   }
   return false;
}

// invoked by the client when it loses the connection to the collaborative
// session; happens when e.g. all other users exit the session
Error reportCollabDisconnected(const json::JsonRpcRequest& request,
                               json::JsonRpcResponse* )
{
   std::string path, id;
   Error error = json::readParams(request.params, &path, &id);
   if (error)
      return error;

   // sync the file's write time if we can--this is fully optional (thus does
   // not fail the RPC) 
   std::vector<boost::shared_ptr<source_database::SourceDocument> > docs;
   error = source_database::list(&docs);
   if (error)
   {
      LOG_ERROR(error);
   }
   else
   {
      BOOST_FOREACH(boost::shared_ptr<source_database::SourceDocument>& pDoc, 
                    docs)
      {
         if (pDoc->path() != path) 
            continue;

         struct stat st; 
         bool cleared = false;
         error = core::system::nfs::statWithCacheClear(
               module_context::resolveAliasedPath(path), &cleared, &st);
         if (error)
         {
            LOG_ERROR(error);
         }
         else if (cleared) 
         {
            std::time_t writeTime = st.st_mtim.tv_sec;
            if (pDoc->lastKnownWriteTime() != writeTime)
            {
               pDoc->setLastKnownWriteTime(writeTime);
               Error error = source_database::put(pDoc);
               if (error)
               {
                  LOG_ERROR(error);
               }
            }
         }

         // exit loop over source docs
         break;
      }
   }

   removeSourceDoc(id);
   return Success();
}

void onSourceDocRemoved(const std::string& id, const std::string& )
{
   removeSourceDoc(id);
}

void removeSourceDoc(const std::string& id)
{
   // when a document is removed from the source database, remove anything we
   // know about the server it was connected to
   bool removed = removeServerForDoc(id);
   if (removed && session::options().getBoolOverlayOption(kSessionCollabServer))
   {
      json::Object evt;
      evt[kActiveFileId] = id;
      if (module_context::isLoadBalanced())
      {
         SessionRoute route = session::routeFromString(core::system::getenv(kRStudioSessionRoute));
         evt[kHostNode] = route.node;
      }
      DistributedEvent distEvt(DistEvtServerCollabEndRequested, evt, module_context::activeSession().id());
      emitDistributedEvent(kDistEvtTargetServer, kDistEvtTargetSession, distEvt);
      return;
   }
}

void onSourceDocRemoveAll()
{
   for (ActiveServers::value_type it : s_activeServers)
      removeSourceDoc(it.first);
}

void onSourceEditorFileSaved(FilePath path)
{
   // ignore saves of files other than the current one
   if (path != s_activeFile)
      return;

   // extract file details from source database
   boost::shared_ptr<source_database::SourceDocument> pDoc;
   safeGetCurrentSourceDoc(&pDoc); 
   if (!pDoc)
      return;

   // extract up-to-date write time
   struct stat st;
   core::system::nfs::statWithCacheClear(path, NULL, &st);
   std::time_t writeTime = st.st_mtim.tv_sec;

   // send details to client. these details are injected by the client into
   // the collaborative editing session to allow us to distinguish between
   // RStudio (collaborative) saves and external modifications.
   json::Object save;
   save["path"] = module_context::createAliasedPath(s_activeFile);
   save["id"] = s_activeFileId;
   save["crc32"] = pDoc->hash();
   save[kWriteTime] = static_cast<boost::int64_t>(writeTime);

   ClientEvent evt(client_events::kCollabEditSaved, save);
   module_context::enqueClientEvent(evt);

   // if there are other collaborators active in this project, let them know
   // that we changed this file (on e.g. NFS they won't otherwise be notified
   // of the change)
   if (project_users::numCollaborators() > 0) 
   {
      // use non-resolved path name for other sessions
      json::Object distSave;
      distSave[kSourceFile] = s_activeFile.getAbsolutePath();
      distSave[kWriteTime] = static_cast<boost::int64_t>(writeTime);

      emitDistributedProjectEvent(DistributedEvent(DistEvtFileSaved,
                                                   distSave,
                                                   module_context::activeSession().id()));
   }
}

} // anonymous namespace

void setCurrentlyEditing(const std::string& path, const std::string& id)
{
   // ignore emtpy IDs
   if (id.empty())
      return;

   // remember this path as our active file
   s_activeFile = module_context::resolveAliasedPath(path);
   s_activeFileId = id;

   // read the source database to find the last update time of the file
   std::time_t lastUpdateTime = date_time::millisecondsSinceEpoch();
   boost::shared_ptr<source_database::SourceDocument> pDoc;
   safeGetCurrentSourceDoc(&pDoc);
   if (pDoc)
      lastUpdateTime = pDoc->lastContentUpdate();

   // let other sessions in this project know which file we're editing
   json::Object evt;
   evt[kSourceFile] = s_activeFile.getAbsolutePath();
   evt[kUpdateTime] = static_cast<boost::int64_t>(lastUpdateTime);
   emitDistributedProjectEvent(DistributedEvent(DistEvtActiveFileChanged,
                                                evt,
                                                module_context::activeSession().id()));
}

bool isSuspendable()
{
   // always suspendable when collab runs on the server
   if (session::options().getBoolOverlayOption(kSessionCollabServer))
      return true;

   // only allow suspend if we don't own any collaborative editing sessions;
   // if we do own a session then we're responsible for letting every other
   // session know when the session is over (even if we're no longer connected
   // to it ourselves)
   return s_startedServers.empty();
}

Error initialize()
{
   using boost::bind;
   using namespace session::module_context;

   source_database::events().onDocRemoved.connect(onSourceDocRemoved);
   source_database::events().onRemoveAll.connect(onSourceDocRemoveAll);

   // listen for suspend/resume/shutdown
   module_context::events().onBackgroundProcessing.connect(
            onBackgroundProcessing);
   module_context::events().onDistributedEvent.connect(onDistributedEvent);
   module_context::events().onDeferredInit.connect(onDeferredInit);
   module_context::events().onSourceEditorFileSaved.connect(
         onSourceEditorFileSaved);

   ExecBlock initBlock;
   initBlock.addFunctions()
      (bind(registerRpcMethod, "report_collab_disconnected",
            reportCollabDisconnected));

   return initBlock.execute();
}

} // namespace collab
} // namespace modules
} // namespace session
} // namespace rstudio
