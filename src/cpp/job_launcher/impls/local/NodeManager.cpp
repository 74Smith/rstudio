/*
 * NodeManager.cpp
 *
 * Copyright (C) 2019 by RStudio, Inc.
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

#include "NodeManager.hpp"

#include <boost/algorithm/string.hpp>
#include <boost/asio.hpp>
#include <boost/bind.hpp>

#include <core/http/Cookie.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>

#include <core/system/PosixSystem.hpp>

#include <server_core/http/SecureCookie.hpp>

#include <launcher/LauncherConfig.hpp>
#include <launcher/Util.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

using namespace core;
using namespace core::system;

NodeManager::NodeManager(boost::asio::io_service& ioService,
                         FileUtils& fileUtils,
                         const std::string& hostname,
                         const boost::posix_time::time_duration& nodeConnectionTimeout) :
   ioService_(ioService),
   fileUtils_(fileUtils),
   hostname_(hostname),
   nodeConnectionTimeout_(nodeConnectionTimeout)
{
}

Error NodeManager::init(const JobRepositoryPtr& jobRepository,
                        const JobStatusNotifierPtr& notifier)
{
   jobRepository_ = jobRepository;
   notifier_ = notifier;

   // load IP addresses - these are cached and returned for each network request for a job
   // to quickly indicate where the job is running
   Error error = populateIpAddresses();
   if (error)
      return error;

   // start a network state listener to handle population of IP addresses when networks change
   // this prevents IP addresses from going stale to ensure jobs are always reachable
   // by keeping their most up-to-date IP information
   networkStateListener_.reset(
            new NetworkStateListener(
               boost::bind(
                  &NodeManager::onNetworkStateChangedCallback,
                  boost::weak_ptr<NodeManager>(boost::static_pointer_cast<NodeManager>(shared_from_this())))));
   networkStateListener_->initialize();

   // start a file monitor to monitor for changes to addresses of
   // other nodes participating in this cluster
   registerFileMonitor();

   return Success();
}

Error NodeManager::populateIpAddresses()
{
   LOCK_MUTEX(mutex_)
   {
      std::vector<IpAddress> addrs;
      Error error = core::system::ipAddresses(&addrs, true);
      if (error)
         return error;

      // copy addresses to ip address list
      std::list<std::string> ipAddresses;
      for (const IpAddress& addr : addrs)
      {
         // remove loop-back and link local addresses
         if (addr.addr.find("127") != 0 &&
             addr.addr.find("::1") != 0 &&
             addr.addr.find("%") == std::string::npos)
         {
            ipAddresses.push_back(addr.addr);
         }
      }

      ipAddresses_[hostname_] = ipAddresses;

      // write IP address file to inform other nodes that our addresses have changed
      return fileUtils_.writeIpAddressesFile(ipAddresses_[hostname_]);
   }
   END_LOCK_MUTEX

   return Success();
}

std::vector<std::string> NodeManager::nodeAddresses(const std::string& host)
{
   std::vector<std::string> addresses;
   LOCK_MUTEX(mutex_)
   {
      auto iter = ipAddresses_.find(host);
      if (iter == ipAddresses_.end())
      {
         util::debugLog([&]{ return "No addresses found for node: " + host; });
         return addresses;
      }

      const std::list<std::string>& hostAddrs = iter->second;
      std::copy(hostAddrs.begin(), hostAddrs.end(), std::back_inserter(addresses));
   }
   END_LOCK_MUTEX

   return addresses;
}

void NodeManager::registerFileMonitor()
{
   auto onError = [this](const Error& error)
   {
      LOG_ERROR(error);

      // unregister existing file monitors
      LOCK_MUTEX(mutex_)
      {
         if (addrsHandle_.has_value())
         {
            file_monitor::unregisterMonitor(addrsHandle_.get());
            addrsHandle_ = boost::none;
         }
      }
      END_LOCK_MUTEX

      // attempt to reregister the monitor
      registerFileMonitor();
   };

   // register monitor to listen for addrs file changes - this informs of of the available
   // notes to communicate with for load balancing purposes
   file_monitor::Callbacks callbacks;
   callbacks.onRegistrationError = onError;
   callbacks.onMonitoringError = onError;
   callbacks.onFilesChanged = boost::bind(
            &NodeManager::onFilesChangedCallback,
            boost::weak_ptr<NodeManager>(boost::static_pointer_cast<NodeManager>(shared_from_this())),
            _1);
   callbacks.onRegistered = boost::bind(
            &NodeManager::onFileMonitorRegisteredCallback,
            boost::weak_ptr<NodeManager>(boost::static_pointer_cast<NodeManager>(shared_from_this())),
            _1, _2);

   file_monitor::registerMonitor(fileUtils_.rootJobsPath(),
                                 true,
                                 file_monitor::excludeDirectoryFilter(hostname_),
                                 callbacks);

   LOCK_MUTEX(mutex_)
   {
      fileMonitorCheckTimer_.reset(new boost::asio::deadline_timer(ioService_));
   }
   END_LOCK_MUTEX

   pollFileMonitor();
}

void NodeManager::pollFileMonitorCallback(const boost::weak_ptr<NodeManager>& weak,
                                          const boost::system::error_code& ec)
{
   if (boost::shared_ptr<NodeManager> instance = weak.lock())
   {
      instance->pollFileMonitor(ec);
   }
}

void NodeManager::pollFileMonitor(const boost::system::error_code& ec)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   file_monitor::checkForChanges();

   LOCK_MUTEX(mutex_)
   {
      fileMonitorCheckTimer_->expires_from_now(boost::posix_time::milliseconds(200));
      fileMonitorCheckTimer_->async_wait(
               boost::bind(&NodeManager::pollFileMonitorCallback,
                           boost::weak_ptr<NodeManager>(boost::static_pointer_cast<NodeManager>(shared_from_this())),
                           boost::asio::placeholders::error));
   }
   END_LOCK_MUTEX
}

void NodeManager::onFileMonitorRegisteredCallback(const boost::weak_ptr<NodeManager>& weak,
                                                  file_monitor::Handle handle,
                                                  const tree<FileInfo>& files)
{
   if (boost::shared_ptr<NodeManager> instance = weak.lock())
   {
      instance->onFileMonitorRegistered(handle, files);
   }
}

void NodeManager::onFileMonitorRegistered(file_monitor::Handle handle,
                                          const tree<FileInfo>& files)
{
   LOCK_MUTEX(mutex_)
   {
      addrsHandle_ = handle;
   }
   END_LOCK_MUTEX

   for (const FileInfo& fileInfo : files)
   {
      updateNetworkFromFile(FilePath(fileInfo.absolutePath()));
   }
}

void NodeManager::onFilesChangedCallback(const boost::weak_ptr<NodeManager>& weak,
                                         const std::vector<FileChangeEvent>& events)
{
   if (boost::shared_ptr<NodeManager> instance = weak.lock())
   {
      instance->onFilesChanged(events);
   }
}

void NodeManager::onFilesChanged(const std::vector<FileChangeEvent>& events)
{
   for (const FileChangeEvent& event : events)
   {
      // skip removed files - this indicates the job was pruned but we handle pruning
      // of the job object internall ourselves
      if (event.type() == FileChangeEvent::FileRemoved)
         continue;

      updateNetworkFromFile(FilePath(event.fileInfo().absolutePath()));
   }
}

void NodeManager::updateNetworkFromFile(const FilePath& file,
                                        bool removed)
{
   if (!file.isRegularFile() || file.filename() != "addrs")
      return;

   LOCK_MUTEX(mutex_)
   {
      // ip address file was created or modified
      // add its information saved in the file
      std::string host = file.parent().filename();

      if (!removed)
      {
         std::list<std::string> ipAddresses;
         Error error = fileUtils_.readIpAddressesFromFile(file, &ipAddresses);
         if (error)
         {
            LOG_ERROR(error);
            LOG_ERROR_MESSAGE("Could not update IP addresses for node " + host);
            return;
         }

         ipAddresses_[host] = ipAddresses;

         // ensure we stream the job statuses from the node (if not already doing so)
         if (!ipAddresses.empty())
            startJobStatusStream(host);
      }
      else
      {
         // file was deleted - perhaps intentionall to remove the node from the pool
         // in that case, delete its cached information
         ipAddresses_.erase(host);
      }
   }
   END_LOCK_MUTEX

   return;
}

void NodeManager::startJobStatusStream(const std::string& node)
{
   // REQUIRES PRIOR SYNCHRONIZATION

   // only start the stream if we actually have addresses to attempt to connect to
   auto iter = ipAddresses_.find(node);
   if (iter == ipAddresses_.end())
      return;

   std::list<std::string> addresses = iter->second;
   if (addresses.empty())
      return;

   // start streaming job statuses from the new node
   // if we do not already have a stream open
   auto nodeIter = nodeStreams_.find(node);
   if (nodeIter != nodeStreams_.end())
   {
      boost::weak_ptr<ConnectionState> weak = nodeIter->second;
      if (boost::shared_ptr<ConnectionState> state = weak.lock())
      {
         // already streaming - do not continue
         return;
      }
   }

   // not streaming, so we need to start a stream
   std::string uri = "/jobs/status";
   auto onResponse = boost::bind(&NodeManager::onJobStatusStreamErrorCallback,
                                 boost::weak_ptr<NodeManager>(shared_from_this()),
                                 systemError(boost::system::errc::protocol_error,
                                             "Job status stream on node " + node +
                                             " returned unexpected non-streaming response",
                                             ERROR_LOCATION),
                                 node);
   auto onError = boost::bind(&NodeManager::onJobStatusStreamErrorCallback,
                              boost::weak_ptr<NodeManager>(shared_from_this()),
                              _1, node);
   auto onChunk = boost::bind(&NodeManager::onJobStatusStreamChunkCallback,
                              boost::weak_ptr<NodeManager>(shared_from_this()),
                              _1, _2, node);

   boost::shared_ptr<ConnectionState> state(
            new ConnectionState{ addresses, node, uri, config().serverUser(), json::Object(),
                                 onResponse, onError, onChunk });

   // save connection state to indicate that we are attempting a stream connection with this node
   // this ensures that other processes that trigger will not attempt to again connect to the node
   nodeStreams_[node] = boost::weak_ptr<ConnectionState>(state);

   connectToNextAddress(state);
}

void NodeManager::onJobStatusStreamErrorCallback(const boost::weak_ptr<NodeManager>& weak,
                                                 const Error& error,
                                                 const std::string& node)
{
   if (boost::shared_ptr<NodeManager> instance = weak.lock())
   {
      instance->onJobStatusStreamError(error, node);
   }
}

void NodeManager::onJobStatusStreamError(const Error& error,
                                         const std::string& node)
{
   LOG_ERROR(error);

   LOCK_MUTEX(mutex_)
   {
      // clear the connection state map to allow this node to be reconnected to
      nodeStreams_.erase(node);
   }
   END_LOCK_MUTEX

   // attempt to restart the node job status stream
   // we will wait after a few seconds to ensure we do not chew up the CPU
   // continuously spinning trying to connect to a bad node
   boost::shared_ptr<boost::asio::deadline_timer> timer(
            new boost::asio::deadline_timer(ioService_));
   timer->expires_from_now(boost::posix_time::seconds(5));

   boost::weak_ptr<NodeManager> weak(shared_from_this());

   auto onTimerExpiration = [=](const boost::system::error_code& ec)
   {
      if (boost::shared_ptr<NodeManager> instance = weak.lock())
      {
         LOCK_MUTEX(instance->mutex_)
         {
            startJobStatusStream(node);
         }
         END_LOCK_MUTEX
      }
   };

   timer->async_wait(onTimerExpiration);
}

bool NodeManager::onJobStatusStreamChunkCallback(const boost::weak_ptr<NodeManager>& weak,
                                                 const http::Response& response,
                                                 const std::string& chunk,
                                                 const std::string& node)
{
   if (boost::shared_ptr<NodeManager> instance = weak.lock())
   {
      return instance->onJobStatusStreamChunk(response, chunk, node);
   }

   return false;
}

bool NodeManager::onJobStatusStreamChunk(const http::Response& response,
                                         const std::string& chunk,
                                         const std::string& node)
{
   if (chunk.empty())
   {
      // the job status stream should never stop, so we need to reconnect to it
      LOCK_MUTEX(mutex_)
      {
         nodeStreams_.erase(node);
         startJobStatusStream(node);
      }
      END_LOCK_MUTEX

      return false;
   }

   // split each object by newline
   std::vector<std::string> objects;
   boost::split(objects, chunk, boost::is_any_of("\n"));

   for (const std::string& object : objects)
   {
      if (object.empty())
         continue;

      json::Value val;
      Error error = json::parse(object, ERROR_LOCATION, &val);
      if (error)
      {
         onJobStatusStreamError(systemError(boost::system::errc::protocol_error,
                                            "Received invalid job status stream object: " + object,
                                            ERROR_LOCATION), node);

         // close stream
         return false;
      }

      if (val.type() != json::ObjectType)
      {
         onJobStatusStreamError(systemError(boost::system::errc::protocol_error,
                                            "Received invalid job status stream object: " + object,
                                            ERROR_LOCATION), node);
         return false;
      }

      json::Object statusObj;

      // read the status object to determine the job that has updated
      // fetch the latest job details, update the job info in memory,
      // and then finally update any connected listeners to notify them
      // that this job has changed state
      // this ensures the most consistency for anyone making repeated calls to this same node
      std::string jobId;
      error = json::readObject(statusObj,
                               "id", &jobId);
      if (error)
      {
         onJobStatusStreamError(systemError(boost::system::errc::protocol_error,
                                            "Received invalid job status stream object: " + object,
                                            ERROR_LOCATION), node);
         return false;
      }

      getJob(jobId, node);
   }

   return true;
}

void NodeManager::getJob(const std::string& jobId,
                         const std::string& node)
{
   boost::shared_ptr<ConnectionState> state;

   LOCK_MUTEX(mutex_)
   {
      boost::weak_ptr<ConnectionState> weak = nodeStreams_[node];
      state = weak.lock();
      if (!state)
      {
         LOG_ERROR_MESSAGE("Could not fetch job " + jobId + " from node " + node +
                           " - no connection state available");
         return;
      }
   }
   END_LOCK_MUTEX

   // make a copy of the state so we do not modify the state being used for streaming
   boost::shared_ptr<ConnectionState> connectionState(new ConnectionState(*state.get()));
   connectionState->uri = "/jobs/" + jobId;

   auto onResponse = boost::bind(&NodeManager::onGetJobResponseCallback,
                                 boost::weak_ptr<NodeManager>(shared_from_this()),
                                 _1);

   auto onError = boost::bind(&NodeManager::onGetJobErrorCallback,
                              boost::weak_ptr<NodeManager>(shared_from_this()),
                              _1);

   connectionState->onResponse = onResponse;
   connectionState->onError = onError;
   connectionState->onChunk = boost::function<bool(const http::Response&, const std::string&)>();

   connectToNextAddress(state);
}

void NodeManager::onGetJobResponse(const http::Response& response)
{
   if (response.statusCode() != http::status::Ok)
   {
      LOG_ERROR_MESSAGE("Invalid status code: " + response.statusMessage());
      return;
   }

   std::string object = response.body();

   json::Value val;
   Error error = json::parse(object, ERROR_LOCATION, &val);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   if (val.type() != json::ObjectType)
   {
      LOG_ERROR_MESSAGE("Invalid job object returned: " + object);
      return;
   }

   json::Object jobObj;
   JobPtr pJob;
   error = Job::fromJson(jobObj, &pJob, false);
   if (error)
   {
      LOG_ERROR_MESSAGE("Invalid job object returned: " + object);
      return;
   }

   // check to see if we already have an entry for this job
   JobPtr existingJob = jobRepository_->getJobById(pJob->id, "*");
   if (existingJob)
   {
      boost::unique_lock<boost::mutex> jobLock = existingJob->lock();

      // job already exists, so update it and its status
      std::string oldStatus = existingJob->status;

      // update the only fields that can actually change post-submission
      existingJob->pid = pJob->pid;
      existingJob->exitCode = pJob->exitCode;
      existingJob->lastUpdateTime = boost::posix_time::microsec_clock::universal_time();
      existingJob->status = oldStatus;

      notifier_->updateJobStatus(jobLock, existingJob, pJob->status);
   }
   else
   {
      // job does not yet exist, so add it and notify of its status
      boost::unique_lock<boost::mutex> jobLock = pJob->lock();
      pJob->lastUpdateTime = boost::posix_time::microsec_clock::universal_time();

      std::string newStatus = pJob->status;
      pJob->status = "";

      jobRepository_->insertJob(pJob);
      notifier_->updateJobStatus(jobLock, pJob, newStatus);
   }
}

void NodeManager::onNetworkStateChangedCallback(const boost::weak_ptr<NodeManager>& weak)
{
   if (boost::shared_ptr<NodeManager> instance = weak.lock())
   {
      instance->onNetworkStateChanged();
   }
}

void NodeManager::onNetworkStateChanged()
{
   // update IP addresses
   Error error = populateIpAddresses();
   if (error)
   {
      LOG_ERROR(error);
      return;
   }
}

void NodeManager::connectToNode(const std::string& node,
                                const std::string& uri,
                                const std::string& username,
                                const http::ResponseHandler& onResponse,
                                const http::ErrorHandler& onError,
                                const http::ChunkHandler& onChunk)
{
   connectToNode(node, uri, username, json::Object(), onResponse, onError, onChunk);
}

void NodeManager::connectToNode(const std::string& node,
                                const std::string& uri,
                                const std::string& username,
                                const json::Object& postData,
                                const http::ResponseHandler& onResponse,
                                const http::ErrorHandler& onError,
                                const http::ChunkHandler& onChunk)
{
   // get the network addresses for the node
   std::list<std::string> addresses;
   LOCK_MUTEX(mutex_)
   {
      auto iter = ipAddresses_.find(node);
      if (iter == ipAddresses_.end())
      {
         onError(systemError(boost::system::errc::host_unreachable,
                             "No addresses found for node: " + node,
                             ERROR_LOCATION));
         return;
      }

      addresses = iter->second;
   }
   END_LOCK_MUTEX

   boost::shared_ptr<ConnectionState> state(
            new ConnectionState{ addresses, node, uri, username, json::Object(postData),
                                 onResponse, onError, onChunk });
   connectToNextAddress(state);
}

void NodeManager::connectToNextAddress(const boost::shared_ptr<ConnectionState>& state)
{
   boost::shared_ptr<http::IAsyncClient> pClient;
   const std::string& address = state->addresses.front();

   if (config().enableSsl())
   {
      pClient = boost::make_shared<http::TcpIpAsyncClientSsl>(ioService_,
                                                              address,
                                                              config().port(),
                                                              true,
                                                              std::string(),
                                                              nodeConnectionTimeout_);
   }
   else
   {
      pClient = boost::make_shared<http::TcpIpAsyncClient>(ioService_,
                                                           address,
                                                           config().port(),
                                                           nodeConnectionTimeout_);
   }

   pClient->request().setHost(address);
   pClient->request().setUri(state->uri);
   pClient->request().setMethod(state->postData.empty() ? "GET" : "POST");
   pClient->request().setHeader("Cookie", createLauncherAuthCookie(state->username, pClient->request()));

   if (!state->postData.empty())
      pClient->request().setBody(json::write(state->postData));

   pClient->execute(
            state->onResponse,
            boost::bind(&NodeManager::onConnectionErrorCallback,
                        boost::weak_ptr<NodeManager>(shared_from_this()),
                        _1, state),
            state->onChunk);
}

void NodeManager::onConnectionErrorCallback(const boost::weak_ptr<NodeManager>& weak,
                                            const Error& error,
                                            const boost::shared_ptr<ConnectionState>& state)
{
   if (boost::shared_ptr<NodeManager> instance = weak.lock())
   {
      instance->onConnectionError(error, state);
   }
}

void NodeManager::onConnectionError(const Error& error,
                                    const boost::shared_ptr<ConnectionState>& state)
{
   util::debugError(error);

   // pop the failed IP address from the list
   state->addresses.pop_front();

   if (state->addresses.empty())
   {
      state->onError(systemError(boost::system::errc::connection_refused,
                                 "Could not connect to remote node: " + state->node,
                                 ERROR_LOCATION));
   }
   else
   {
      // keep trying to connect with the remaining IP addresses
      connectToNextAddress(state);
   }
}

std::string NodeManager::createLauncherAuthCookie(const std::string& username,
                                                  const http::Request& request)
{
   http::Cookie authCookie =
         http::secure_cookie::createSecureCookie("user-id",
                                                 username,
                                                 request,
                                                 boost::posix_time::time_duration(0, 5, 0, 0), // 5 minutes
                                                 "/",
                                                 false);
   return authCookie.cookieHeaderValue();
}

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
