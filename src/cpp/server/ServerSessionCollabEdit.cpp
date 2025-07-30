/*
 * ServerSessionCollabEdit.cpp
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

#include "ServerSessionCollabEdit.hpp"

#include <boost/filesystem.hpp>
#include <boost/algorithm/string.hpp>
#include <boost/foreach.hpp>

#include <sys/types.h>
#include <unistd.h>
#include <limits.h>
#include <fstream>

#include <core/DistributedEvents.hpp>
#include <server_core/UrlPorts.hpp>
#include <server_core/collab/FilebaseHost.hpp>
#include <core/FileSerializer.hpp>
#include <core/FileLock.hpp>
#include <core/system/Process.hpp>
#include <core/system/Crypto.hpp>
#include <core/system/PosixNfs.hpp>
#include <core/Exec.hpp>

#include <shared_core/SafeConvert.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerProcessSupervisor.hpp>
#include "../ServerDistributedEvents.hpp"

#include <server/load_balancer/Config.hpp>
#include "load_balancer/LoadBalancer.hpp"

#define kActiveFileId  "active_file_id"
#define kInitialData   "initial_data"
#define kSourceFile    "source_file"
#define kHostNode      "host_node"
#define kHostPort      "host_port"

using namespace rstudio::core;
using namespace rstudio::server_core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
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

void onCollabServerStarted(const std::string& activeFileId,
                           const std::string& sessionId,
                           const FilePath& initialData,
                           const FilePath& sourceFile,
                           int port)
{
   std::string hostPort = safe_convert::numberToString(port);
   std::string hostNode;
   if (load_balancer::isLoadBalanced())
   {
      hostNode = load_balancer::config().localNode().toString();
   }

   // connect to the server ourselves
   CollabServer server(hostPort, hostNode, sourceFile.getAbsolutePath());
   json::Object obj = server.toJson();
   obj[kActiveFileId] = activeFileId;
   obj[kInitialData] = initialData.getAbsolutePath();
   core::distributed_events::emitDistributedEvent(kDistEvtTargetSession, sessionId, 
                                            DistributedEvent(DistEvtServerCollabStarted, obj));
}

void onCollabServerStartFailed(const std::string& activeFileId,
                               const std::string& sessionId,
                               const FilePath& initialData,
                               core::Error error)
{
   LOG_ERROR(error);

   json::Object obj;
   obj[kActiveFileId] = activeFileId;
   obj[kInitialData] = initialData.getAbsolutePath();
   core::distributed_events::emitDistributedEvent(kDistEvtTargetSession, sessionId, 
                                            DistributedEvent(DistEvtServerCollabFailed, obj));

   s_startedServers.erase(activeFileId);
}

void onCollabServerCompleted(const std::string& activeFileId,
                             const std::string& sessionId)
{
   json::Object obj;
   obj[kActiveFileId] = activeFileId;
   core::distributed_events::emitDistributedEvent(kDistEvtTargetSession, sessionId, 
                                            DistributedEvent(DistEvtServerCollabEnded, obj));

   s_startedServers.erase(activeFileId);
}

void startCollabServer(const std::string& activeFileId,
                       const std::string& sessionId,
                       FilePath sourceFilePath, FilePath initialDataPath)
{
   ::collab::SupervisedRunner runner = [](const std::string& executable,
                                          const std::vector<std::string>& args,
                                          const core::system::ProcessOptions& options,
                                          const core::system::ProcessCallbacks& cb)
   {
      return server::process_supervisor::runProgram(executable, args, options, cb);
   };

   // start a new server
   FilePath filebasePath = getServerPathOption(kFilebasePath);
   boost::shared_ptr<::collab::FilebaseHost> host = boost::make_shared<::collab::FilebaseHost>();
   Error error = host->start(
            filebasePath.getAbsolutePath(),
            initialDataPath.getAbsolutePath(),
            runner,
            boost::bind(onCollabServerStarted, activeFileId, sessionId, initialDataPath, sourceFilePath, _1),
            boost::bind(onCollabServerStartFailed, activeFileId, sessionId, initialDataPath, _1),
            boost::bind(onCollabServerCompleted, activeFileId, sessionId));
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   s_startedServers[activeFileId] = host;
}

void stopCollabServer(const std::string& activeFileId)
{
   s_startedServers.erase(activeFileId);
}

void handleDistributedEvent(const DistributedEvent& event)
{
   // filter for events we're concerned with
   if (!(event.type() == DistEvtServerCollabStartRequested ||
         event.type() == DistEvtServerCollabEndRequested))
   {
      return;
   }

   if (load_balancer::isLoadBalanced())
   {
      // extract the node to see if this is addressed to this node
      std::string node;
      Error error = json::readObject(event.data(),
                                     kHostNode, node);
      if (error)
      {
         LOG_ERROR(error);
         return;
      }
      if (node != load_balancer::config().localNode().toString())
         return;
   }

   // extract the file id with which the event is associated
   std::string activeFileId;
   Error error = json::readObject(event.data(),
                                 kActiveFileId, activeFileId);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }
   if (event.type() == DistEvtServerCollabStartRequested)
   {
      // extract the files with which the event is associated
      std::string sourceFile;
      std::string initialData;
      Error error = json::readObject(event.data(),
                                     kSourceFile, sourceFile,
                                     kInitialData, initialData);
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      startCollabServer(activeFileId, event.origin(), FilePath(sourceFile), FilePath(initialData));
   }
   else if (event.type() == DistEvtServerCollabEndRequested)
   {
      stopCollabServer(activeFileId);
   }
}

} // anonymous namespace

Error initialize()
{
   server::distributed_events::addServerDistributedEventHandler(handleDistributedEvent);
   return Success();
}

} // namespace collab
} // namespace server
} // namespace rstudio
