/*
 * NodeManager.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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
#include <core/http/AuthCookies.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>

#include <core/system/Crypto.hpp>
#include <core/system/PosixSystem.hpp>

#include <server_core/http/SecureCookie.hpp>
#include <server_core/sessions/SessionSignature.hpp>

#include <launcher/LauncherConfig.hpp>
#include <launcher/LauncherKey.hpp>
#include <launcher/Util.hpp>

#include "Options.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

using namespace core;
using namespace core::system;

NodeManager::NodeManager(boost::asio::io_service& ioService,
                         FileUtils& fileUtils,
                         const std::string& pluginName,
                         const std::string& hostname,
                         const boost::posix_time::time_duration& nodeConnectionTimeout,
                         const boost::posix_time::time_duration& streamIdleTimeout) :
   ioService_(ioService),
   fileUtils_(fileUtils),
   pluginName_(pluginName),
   hostname_(hostname),
   nodeConnectionTimeout_(nodeConnectionTimeout),
   streamIdleTimeout_(streamIdleTimeout)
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

   // start a timer to monitor for changes to addresses of
   // other nodes participating in this cluster - this used to be handled
   // by a file monitor, but that does not work on NFS
   // see https://stackoverflow.com/questions/4231243/inotify-with-nfs
   pollForNodeChanges(boost::system::error_code());

   return Success();
}

Error NodeManager::populateIpAddresses()
{
   LOCK_MUTEX(mutex_)
   {
      std::vector<posix::IpAddress> addrs;
      Error error = core::system::ipAddresses(&addrs, true);
      if (error)
         return error;

      // copy addresses to ip address list
      std::list<std::string> ipAddresses;
      for (const posix::IpAddress& addr : addrs)
      {
         // remove loop-back and link local addresses
         if (addr.Address.find("127") != 0 &&
             addr.Address.find("::1") != 0 &&
             addr.Address.find("%") == std::string::npos)
         {
            ipAddresses.push_back(addr.Address);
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

void NodeManager::pollForNodeChanges(const boost::system::error_code& ec)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   // continuously check for addr files under the root jobs path to ensure that
   // we have an up-to-date list of nodes and their network addresses
   std::vector<core::FilePath> children;
   auto getAddrFiles = [&](const FilePath& file) mutable
   {
      if (file.getFilename() == "addrs")
      {
         children.push_back(file);
      }

      return true;
   };

   Error error = fileUtils_.rootJobsPath().getChildrenRecursive(boost::bind<bool>(getAddrFiles, _2));
   if (error)
   {
      error.addProperty("description", "Could not detect additional Local plugin nodes");
      LOG_ERROR(error);
   }

   // make sure our IP address file comes first so we process our IPs first
   // this makes sure that any IP address deduping from other nodes works correctly
   // since our IPs need to be present first for that to work
   auto predicate = [&](const FilePath& path)
   {
      return path.getParent().getFilename() == hostname_;
   };
   auto iter = std::find_if(children.begin(), children.end(), predicate);
   if (iter != children.end() && children.size() > 1)
   {
      // move our IP address to the front, swapping with the actual first element
      std::iter_swap(iter, children.begin());
   }

   std::set<std::string> hosts;
   if (!children.empty())
   {
      for (const FilePath& file : children)
      {
         hosts.insert(file.getParent().getFilename());
         updateNetworkFromFile(file);
      }
   }

   // check for any nodes that no longer have matching addrs files
   // these represent nodes that have gone offline which we should stop
   // attempting to contact
   // note if our own ip file has been removed, we need to repopulate it
   bool repopulateIpAddresses = false;
   UNIQUE_LOCK_MUTEX(mutex_, lock)
   {
      for (auto iter = ipAddresses_.begin(); iter != ipAddresses_.end();)
      {
         const std::string& host = iter->first;
         if (hosts.count(host) == 0)
         {
            if (host == hostname_)
            {
               // some external process (such as another local launcher process on this machine)
               // has cleaned up our addrs file (such as if it exited for some reason) - we need to
               // ensure that this file is rewritten, or other nodes will stop connecting to us
               repopulateIpAddresses = true;
               ++iter;
            }
            else
            {
               // host was previously recorded, but no longer has an addrs file
               // this host needs to be removed
               iter = ipAddresses_.erase(iter);

               // stop streaming connection to the node if we have one
               stopNodeStream(lock, host);
            }
         }
         else
         {
            ++iter;
         }
      }
   }
   END_LOCK_MUTEX

   if (repopulateIpAddresses)
      onNetworkStateChanged();

   // restart node timer to continuously perform the check operation
   nodeCheckTimer_.reset(new boost::asio::deadline_timer(ioService_));
   nodeCheckTimer_->expires_from_now(boost::posix_time::seconds(10));
   nodeCheckTimer_->async_wait(
            boost::bind(&NodeManager::pollForNodeChangesCallback,
                        boost::weak_ptr<NodeManager>(boost::static_pointer_cast<NodeManager>(shared_from_this())),
                        boost::asio::placeholders::error));
}

void NodeManager::updateNetworkFromFile(const FilePath& file)
{
   if (file.getFilename() != "addrs")
      return;

   UNIQUE_LOCK_MUTEX(mutex_, lock)
   {
      // ip address file was created or modified
      // add its information saved in the file
      std::string host = file.getParent().getFilename();

      std::list<std::string> ipAddresses;
      Error error = fileUtils_.readIpAddressesFromFile(file, &ipAddresses);
      if (error)
      {
         LOG_ERROR(error);
         LOG_ERROR_MESSAGE("Could not update IP addresses for node " + host);
         return;
      }

      // ensure we don't save any addresses from the node that we share
      // to ensure that we don't attempt to connect to ourselves
      // (some docker addresses may be present on all nodes in a fleet, for example)
      std::list<std::string> uniqueAddresses;
      for (const std::string& address : ipAddresses)
      {
         bool skipAddress = false;

         if (host != hostname_)
         {
            for (const std::string& ourAddress : ipAddresses_[hostname_])
            {
               if (address == ourAddress)
               {
                  skipAddress = true;
                  break;
               }
            }
         }

         if (!skipAddress)
            uniqueAddresses.push_back(address);
      }
      ipAddresses_[host] = uniqueAddresses;

      // ensure we stream the job statuses from the node (if not already doing so)
      // also, do not connect to ourselves (only connect to other nodes)
      if (!uniqueAddresses.empty() && host != hostname_)
         fetchNodeJobState(lock, host);
   }
   END_LOCK_MUTEX
}

void NodeManager::fetchNodeJobState(const boost::unique_lock<boost::mutex>& lock,
                                    const std::string& node)
{
   BOOST_ASSERT(lock.owns_lock());

   // only attempt to connect if we have addresses to connect to
   auto iter = ipAddresses_.find(node);
   if (iter == ipAddresses_.end())
      return;

   std::list<std::string> addresses = iter->second;
   if (addresses.empty())
      return;

   // do not attempt to fetch job state while streaming job statuses
   auto nodeIter = nodeStreams_.find(node);
   if (nodeIter != nodeStreams_.end())
   {
      boost::weak_ptr<ConnectionState> weak = nodeIter->second;
      if (boost::shared_ptr<ConnectionState> state = weak.lock())
      {
         // already streaming - do not continue
         return;
      }
      else
      {
         LOG_DEBUG_MESSAGE("Node stream exists but weak pointer could not be upgraded");
      }
   }

   // save our "connection id" to indicate that we are in the process of fetching job state for the node
   // any previously issued connection IDs will be invalidated so we do not overwrite with stale information
   std::uintmax_t connectionId = incrementConnectionId(lock, node, true);

   std::string uri = "/jobs";
   auto onResponse = boost::bind(&NodeManager::onGetJobResponseCallback,
                                 boost::weak_ptr<NodeManager>(shared_from_this()),
                                 _1, node, connectionId, "*", boost::posix_time::microsec_clock::universal_time());
   auto onError = boost::bind(&NodeManager::onGetJobErrorCallback,
                              boost::weak_ptr<NodeManager>(shared_from_this()),
                              _1, node, connectionId, "*");

   boost::shared_ptr<ConnectionState> state(
            new ConnectionState{ addresses, node, uri, config().serverUser(), json::Object(),
                                 onResponse, onError, http::ChunkHandler() });

   connectToNextAddress(state);
}

std::uintmax_t NodeManager::incrementConnectionId(const boost::unique_lock<boost::mutex>& lock,
                                                  const std::string& node,
                                                  bool saveId)
{
   BOOST_ASSERT(lock.owns_lock());

   std::uintmax_t id = ++connectionId_;
   if (saveId)
      nodeDownloads_[node] = id;
   return id;
}

std::uintmax_t NodeManager::currentNodeDownloadId(const boost::unique_lock<boost::mutex>& lock,
                                                  const std::string& node)
{
   BOOST_ASSERT(lock.owns_lock());

   auto iter = nodeDownloads_.find(node);
   if (iter == nodeDownloads_.end())
      return 0;

   return iter->second;
}

void NodeManager::stopNodeStream(const boost::unique_lock<boost::mutex>& lock,
                                 const std::string& node)
{
   BOOST_ASSERT(lock.owns_lock());

   auto nodeIter = nodeStreams_.find(node);
   if (nodeIter != nodeStreams_.end())
   {
      boost::weak_ptr<ConnectionState> state = nodeIter->second;
      if (boost::shared_ptr<ConnectionState> state = nodeIter->second.lock())
      {
         if (boost::shared_ptr<http::IAsyncClient> client = state->client.lock())
         {
            client->close();
         }
      }

      nodeStreams_.erase(node);
      LOG_DEBUG_MESSAGE("Erased node stream connection info");
   }
}

void NodeManager::getJob(const std::string& node,
                         const std::string& jobId)
{
   LOG_DEBUG_MESSAGE("Fetching job details for " + jobId + " from node " + node);

   UNIQUE_LOCK_MUTEX(mutex_, lock)
   {
      boost::weak_ptr<ConnectionState> weak = nodeStreams_[node];
      boost::shared_ptr<ConnectionState> state = weak.lock();
      if (!state)
      {
         LOG_ERROR_MESSAGE("Could not fetch job " + jobId + " from node " + node +
                           " - no connection state available");
         return;
      }

      // make a copy of the state so we do not modify the state being used for streaming
      boost::shared_ptr<ConnectionState> connectionState(new ConnectionState(*state.get()));
      connectionState->uri = "/jobs/" + jobId;

      // get a connection ID for this request - this will allow us to ignore
      // the response if it is older than a full jobs download for the node
      std::uintmax_t connectionId = incrementConnectionId(lock, node, false);

      lock.unlock();

      auto onResponse = boost::bind(&NodeManager::onGetJobResponseCallback,
                                    boost::weak_ptr<NodeManager>(shared_from_this()),
                                    _1, node, connectionId, jobId, boost::posix_time::microsec_clock::universal_time());

      auto onError = boost::bind(&NodeManager::onGetJobErrorCallback,
                                 boost::weak_ptr<NodeManager>(shared_from_this()),
                                 _1, node, connectionId, jobId);

      connectionState->onResponse = onResponse;
      connectionState->onError = onError;
      connectionState->onChunk = boost::function<bool(const http::Response&, const std::string&)>();

      connectToNextAddress(connectionState);
   }
   END_LOCK_MUTEX
}

void NodeManager::onGetJobError(const Error& error,
                                const std::string& node,
                                std::uintmax_t connectionId,
                                const std::string& jobId)
{
   UNIQUE_LOCK_MUTEX(mutex_, lock)
   {
      // if this get job request is stale, just ignore the failure
      // since we have a newer full download request
      if (currentNodeDownloadId(lock, node) > connectionId)
         return;
   }
   END_LOCK_MUTEX

   LOG_ERROR(error);
   LOG_DEBUG_MESSAGE("Failed to get details for job " + jobId + " from node " + node + " - retrying operation");

   // attempt to restart the get job operation
   // we will wait after a few seconds to ensure we do not chew up the CPU
   // continuously spinning trying to connect to a bad node
   boost::shared_ptr<boost::asio::deadline_timer> timer(new boost::asio::deadline_timer(ioService_));
   timer->expires_from_now(boost::posix_time::seconds(5));

   boost::weak_ptr<NodeManager> weak(shared_from_this());

   auto onTimerExpiration = [=](const boost::system::error_code& ec)
   {
      if (ec == boost::asio::error::operation_aborted)
         return;

      if (boost::shared_ptr<NodeManager> instance = weak.lock())
      {
         if (jobId == "*")
         {
            UNIQUE_LOCK_MUTEX(mutex_, lock)
            {
               instance->fetchNodeJobState(lock, node);
            }
            END_LOCK_MUTEX
         }
         else
            instance->getJob(node, jobId);
      }

      timer->cancel();
   };

   timer->async_wait(onTimerExpiration);
}

void NodeManager::onGetJobResponse(const http::Response& response,
                                   const std::string& node,
                                   std::uintmax_t connectionId,
                                   const std::string& jobId,
                                   const boost::posix_time::ptime& timestamp)
{
   // ignore this response if the connection ID is older than a full download for this node
   UNIQUE_LOCK_MUTEX(mutex_, lock)
   {
      if (currentNodeDownloadId(lock, node) > connectionId)
         return;
   }
   END_LOCK_MUTEX

   if (response.statusCode() != http::status::Ok)
   {
      onGetJobError(systemError(boost::system::errc::protocol_error,
                                "Invalid status code received for job " + jobId + " - " +
                                response.statusMessage(),
                                ERROR_LOCATION),
                    node, connectionId, jobId);
      return;
   }

   std::string payload = response.body();
   LOG_DEBUG_MESSAGE("Job data for job " + jobId + " received from node " + node + ": " + payload);

   json::Value val;
   Error error = val.parse(payload);
   if (error)
   {
      log::logError(error, ERROR_LOCATION);
      return;
   }

   std::vector<json::Object> jobObjects;

   if (jobId == "*")
   {
      if (!val.isArray())
      {
         onGetJobError(systemError(boost::system::errc::protocol_error,
                                   "Invalid jobs array returned from node " + node +
                                   " - " + payload,
                                   ERROR_LOCATION),
                       node, connectionId, jobId);
         return;
      }

      json::Array jobsArray = val.getArray();
      for (const json::Value& jobVal : jobsArray)
      {
         if (!jobVal.isObject())
         {
            onGetJobError(systemError(boost::system::errc::protocol_error,
                                      "Invalid job objected returned from node " + node +
                                      + " for job " + jobId + " - " + payload,
                                      ERROR_LOCATION),
                          node, connectionId, jobId);
            return;
         }

         jobObjects.push_back(jobVal.getValue<json::Object>());
      }
   }
   else
   {
      if (!val.isObject())
      {
         onGetJobError(systemError(boost::system::errc::protocol_error,
                                   "Invalid job objected returned from node " + node +
                                   + " for job " + jobId + " - " + payload,
                                   ERROR_LOCATION),
                       node, connectionId, jobId);
         return;
      }

      jobObjects.push_back(val.getValue<json::Object>());
   }

   for (const json::Object& jobObj : jobObjects)
   {
      JobPtr pJob;
      error = Job::fromJson(jobObj, &pJob, false);
      if (error)
      {
         onGetJobError(systemError(boost::system::errc::protocol_error,
                                   "Invalid job objected returned from node " + node +
                                   + " - " + jobObj.write(),
                                   ERROR_LOCATION),
                       node, connectionId, jobId);
         return;
      }

      // the job object fetched returns an encoded job ID, but we need to store the job with
      // the internal ID representation
      std::string jobId = pJob->id;
      std::string cluster;
      if (!util::decodeJobId(jobId, &cluster, &pJob->id))
      {
         onGetJobError(systemError(boost::system::errc::protocol_error,
                                   "Invalid job objected returned from node " + node +
                                   + " - " + jobObj.write(),
                                   ERROR_LOCATION),
                       node, connectionId, jobId);
         return;
      }

      // ignore the job if it is not from the same cluster as this local cluster
      if (cluster != pluginName_)
         continue;

      // only update the details for this job if we downloaded it from the owning node
      // each job is downloaded once per node due to the way the streaming mechanism works
      // so we want to ensure we only actually record its details once instead of for every node
      if (pJob->host != node)
         continue;

      // check to see if we already have an entry for this job
      JobPtr existingJob = jobRepository_->getJobById(pJob->id, "*");
      if (existingJob)
      {
         boost::unique_lock<boost::mutex> jobLock = existingJob->lock();

         // job already exists, so update it and its status
         // update the only fields that can actually change post-submission
         existingJob->pid = pJob->pid;
         existingJob->exitCode = pJob->exitCode;

         notifier_->updateJobStatus(jobLock, existingJob, pJob->status, std::string(), timestamp);
      }
      else
      {
         // job does not yet exist, so add it and notify of its status
         boost::unique_lock<boost::mutex> jobLock = pJob->lock();

         std::string newStatus = pJob->status;
         pJob->status = "";

         // note - we just downloaded this job for the first time from the owning node
         // as such, it has its own lastUpdateTime relative to its own clock which may not be in sync with our own
         // because of this, we need to ensure that the lastUpdateTime is not set so that the update is not discarded
         pJob->lastUpdateTime = boost::posix_time::not_a_date_time;

         jobRepository_->insertJob(pJob);
         notifier_->updateJobStatus(jobLock, pJob, newStatus, std::string(), timestamp);
      }
   }

   // if this was a full download, start a job status stream to continue
   // fetching the latest job information from the node
   if (jobId == "*")
      startJobStatusStream(node);
}

void NodeManager::startJobStatusStream(const std::string& node)
{
   boost::shared_ptr<ConnectionState> state;

   LOCK_MUTEX(mutex_)
   {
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
         if (state = weak.lock())
         {
            // already streaming - do not continue
            LOG_DEBUG_MESSAGE("Stream already in progress for node " + node + " - returning");
            return;
         }
         else
         {
            LOG_DEBUG_MESSAGE("Node stream for node " + node + " exists but weak pointer could not be upgraded");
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
                                 _1, _2, node, boost::make_shared<boost::asio::deadline_timer>(ioService_),
                                 boost::make_shared<std::atomic_bool>(false));

      state.reset(new ConnectionState{ addresses, node, uri, config().serverUser(), json::Object(),
                                       onResponse, onError, onChunk });

      // save connection state to indicate that we are attempting a stream connection with this node
      // this ensures that other processes that trigger will not attempt to again connect to the node
      nodeStreams_[node] = boost::weak_ptr<ConnectionState>(state);
      LOG_DEBUG_MESSAGE("Saved node stream connection info");
   }
   END_LOCK_MUTEX

   LOG_DEBUG_MESSAGE("Starting job status stream for node " + node);
   connectToNextAddress(state);
}

void NodeManager::onJobStatusStreamError(const Error& error,
                                         const std::string& node)
{
   LOG_ERROR(error);

   UNIQUE_LOCK_MUTEX(mutex_, lock)
   {
      // clear the connection state map to allow this node to be reconnected to
      stopNodeStream(lock, node);
   }
   END_LOCK_MUTEX

   // attempt to restart the node job status stream
   // we will wait after a few seconds to ensure we do not chew up the CPU
   // continuously spinning trying to connect to a bad node
   boost::shared_ptr<boost::asio::deadline_timer> timer(new boost::asio::deadline_timer(ioService_));
   timer->expires_from_now(boost::posix_time::seconds(5));

   boost::weak_ptr<NodeManager> weak(shared_from_this());

   auto onTimerExpiration = [=](const boost::system::error_code& ec)
   {
      if (ec == boost::asio::error::operation_aborted)
         return;

      if (boost::shared_ptr<NodeManager> instance = weak.lock())
      {
         startJobStatusStream(node);
      }

      timer->cancel();
   };

   timer->async_wait(onTimerExpiration);
}

bool NodeManager::onJobStatusStreamChunkCallback(const boost::weak_ptr<NodeManager>& weak,
                                                 const http::Response& response,
                                                 const std::string& chunk,
                                                 const std::string& node,
                                                 const boost::shared_ptr<boost::asio::deadline_timer>& idleTimer,
                                                 const boost::shared_ptr<std::atomic_bool>& streamRestarted)
{
   if (boost::shared_ptr<NodeManager> instance = weak.lock())
   {
      return instance->onJobStatusStreamChunk(response, chunk, node, idleTimer, streamRestarted);
   }

   return false;
}

bool NodeManager::onJobStatusStreamChunk(const http::Response& response,
                                         const std::string& chunk,
                                         const std::string& node,
                                         const boost::shared_ptr<boost::asio::deadline_timer>& idleTimer,
                                         const boost::shared_ptr<std::atomic_bool>& streamRestarted)
{
   if (chunk.empty())
   {
      LOG_DEBUG_MESSAGE("Received empty stream chunk from node " + node + " - resetting connection");

      // the job status stream should never stop, so we need to reconnect to it
      maybeRestartJobStatusStream(node, streamRestarted);

      return false;
   }

   LOG_DEBUG_MESSAGE("Received chunk from node " + node + ": " + chunk);

   // bump idle timer - this timer ensures that if no data is received on the stream
   // after a set period of time, we forcefully reconnect it
   // this guards against the possibility of the stream becoming "dead" due to network
   // drops (such as load balancers silently killing the connection or nodes going down)
   UNIQUE_LOCK_MUTEX(mutex_, lock)
   {
      if (!streamIdleTimeout_.is_special())
      {
         LOG_DEBUG_MESSAGE("Bumping idle timer for node " + node);

         idleTimer->expires_from_now(streamIdleTimeout_);
         idleTimer->async_wait(boost::bind(&NodeManager::onStreamIdleTimerCallback,
                                           boost::weak_ptr<NodeManager>(shared_from_this()),
                                           _1, node, streamRestarted));
      }
   }
   END_LOCK_MUTEX

   // split each object by newline
   std::vector<std::string> objects;
   boost::split(objects, chunk, boost::is_any_of("\n"));

   for (const std::string& object : objects)
   {
      if (object.empty())
         continue;

      json::Value val;
      Error error = val.parse(object);
      if (error)
      {
         onJobStatusStreamError(systemError(boost::system::errc::protocol_error,
                                            "Received invalid job status stream object: " + object,
                                            ERROR_LOCATION), node);

         // close stream
         return false;
      }

      if (!val.isObject())
      {
         onJobStatusStreamError(systemError(boost::system::errc::protocol_error,
                                            "Received invalid job status stream object: " + object,
                                            ERROR_LOCATION), node);
         return false;
      }

      json::Object statusObj = val.getObject();

      // read the status object to determine the job that has updated
      // fetch the latest job details if the status has changed
      // from what we have in memory
      std::string jobId, status;
      error = json::readObject(statusObj,
                               "id", jobId,
                               "status", status);
      if (error)
      {
         onJobStatusStreamError(systemError(boost::system::errc::protocol_error,
                                            "Received invalid job status stream object: " + object,
                                            ERROR_LOCATION), node);
         return false;
      }

      // the jobID we received from the launcher is encoded - we need to decode it so
      // we have the plugin's internal ID for the job
      std::string cluster;
      std::string decodedJobId;
      if (!util::decodeJobId(jobId, &cluster, &decodedJobId))
      {
         onJobStatusStreamError(systemError(boost::system::errc::protocol_error,
                                            "Received invalid malformed job ID in stream object: " + object,
                                            ERROR_LOCATION), node);
         return false;
      }

      // ignore the job if it is not from the same cluster as this local cluster
      if (cluster != pluginName_)
         continue;

      // check to see if we already have an entry for this job
      JobPtr existingJob = jobRepository_->getJobById(decodedJobId, "*");
      if (existingJob)
      {
         // job exists in memory, compare its status, and if it differs,
         // fetch the whole job from the node
         boost::unique_lock<boost::mutex> jobLock = existingJob->lock();

         if (existingJob->status != status)
         {
            // we do not need to fetch the node if this is a previous state than what we currently have
            // or the job is in a terminal state
            if (!Job::Status::isTerminal(existingJob->status) &&
                !(status == Job::Status::Pending && existingJob->status == Job::Status::Running))
            {
               getJob(node, jobId);
            }
         }
      }
      else
      {
         // we dont have the job, so fetch it from the node
         getJob(node, jobId);
      }
   }

   return true;
}

void NodeManager::maybeRestartJobStatusStream(const std::string& node,
                                              const boost::shared_ptr<std::atomic_bool>& streamRestarted)
{
   // in some cases, the idle timer (established above) can cause the stream chunk callback
   // to execute when forcefully closing the connection, due to an inconsistency in the way
   // the error code is reported from boost (operation aborted versus a remote close error)
   //
   // this can cause both the callback and the idle timer to restart the job status stream
   // in quick succession, ending in two streams being opened and one being orphaned, leading
   // to an eventual connection pileup - this method prevents that from happening by ensuring
   // that only one code path can actually restart the stream
   bool alreadyRestarted = streamRestarted->exchange(true);
   if (alreadyRestarted)
   {
      LOG_DEBUG_MESSAGE("The job status stream was already restarted for node " + node + " - cancelling duplicate stream start");
      return;
   }

   UNIQUE_LOCK_MUTEX(mutex_, lock)
   {
      // remove stream connection so we can reconnect
      stopNodeStream(lock, node);
   }
   END_LOCK_MUTEX

   startJobStatusStream(node);
}

void NodeManager::onStreamIdleTimerCallback(const boost::weak_ptr<NodeManager>& weak,
                                            const boost::system::error_code& ec,
                                            const std::string& node,
                                            const boost::shared_ptr<std::atomic_bool>& streamRestarted)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   if (boost::shared_ptr<NodeManager> instance = weak.lock())
   {
      LOG_DEBUG_MESSAGE("Stream for node " + node + " timed out. Restarting.");

      // reconnect the stream
      instance->maybeRestartJobStatusStream(node, streamRestarted);
   }
}

void NodeManager::onNetworkStateChanged()
{
   // update IP addresses
   Error error = populateIpAddresses();
   if (error)
      LOG_ERROR(error);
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
                                                              options().verifySslCerts(),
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

   state->client = boost::weak_ptr<http::IAsyncClient>(pClient);

   pClient->request().setHost(address);
   pClient->request().setUri(state->uri);
   pClient->request().setMethod(state->postData.isEmpty() ? "GET" : "POST");
   pClient->request().setHeader("Cookie", createLauncherAuthCookie(state->username, pClient->request()));

   if (!state->postData.isEmpty())
      pClient->request().setBody(state->postData.write());

   // stamp required auth signature on request
   Error error = server_core::sessions::signRequest(launcherKey(), pClient->request(), false);
   if (error)
      LOG_ERROR(error);

   pClient->execute(
            state->onResponse,
            boost::bind(&NodeManager::onConnectionErrorCallback,
                        boost::weak_ptr<NodeManager>(shared_from_this()),
                        _1, state),
            state->onChunk);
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
         http::secure_cookie::createSecureCookie(kUserIdCookie,
                                                 username,
                                                 request,
                                                 boost::posix_time::time_duration(0, 5, 0, 0)); // 5 minutes
   return authCookie.cookieHeaderValue();
}

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
