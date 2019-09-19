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

Error NodeManager::init()
{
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

   connectToNextAddress(addresses, node, uri, username, onResponse, onError, onChunk);
}

void NodeManager::connectToNextAddress(const std::list<std::string>& addresses,
                                       const std::string& node,
                                       const std::string& uri,
                                       const std::string& username,
                                       const http::ResponseHandler& onResponse,
                                       const http::ErrorHandler& onError,
                                       const http::ChunkHandler& onChunk)
{
   boost::shared_ptr<http::IAsyncClient> pClient;
   const std::string& address = addresses.front();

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
   pClient->request().setUri(uri);
   pClient->request().setMethod("GET");
   pClient->request().setHeader("Cookie", createLauncherAuthCookie(username, pClient->request()));

   pClient->execute(
            onResponse,
            boost::bind(&NodeManager::onConnectionErrorCallback,
                        boost::weak_ptr<NodeManager>(shared_from_this()),
                        _1, addresses, node, uri, username, onResponse, onError, onChunk),
            onChunk);
}

void NodeManager::onConnectionErrorCallback(const boost::weak_ptr<NodeManager>& weak,
                                            const Error& error,
                                            std::list<std::string>& addresses,
                                            const std::string& node,
                                            const std::string& uri,
                                            const std::string& username,
                                            const http::ResponseHandler& onResponse,
                                            const http::ErrorHandler& onError,
                                            const http::ChunkHandler& onChunk)
{
   if (boost::shared_ptr<NodeManager> instance = weak.lock())
   {
      instance->onConnectionError(error, addresses, node, uri, username, onResponse, onError, onChunk);
   }
}

void NodeManager::onConnectionError(const Error& error,
                                    std::list<std::string>& addresses,
                                    const std::string& node,
                                    const std::string& uri,
                                    const std::string& username,
                                    const http::ResponseHandler& onResponse,
                                    const http::ErrorHandler& onError,
                                    const http::ChunkHandler& onChunk)
{
   util::debugError(error);

   // pop the failed IP address from the list
   addresses.pop_front();

   if (addresses.empty())
   {
      onError(systemError(boost::system::errc::connection_refused,
                          "Could not connect to remote node: " + node,
                          ERROR_LOCATION));
   }
   else
   {
      // keep trying to connect with the remaining IP addresses
      connectToNextAddress(addresses, node, uri, username, onResponse, onError, onChunk);
   }
}

std::string NodeManager::createLauncherAuthCookie(const std::string& username,
                                                  const http::Request& request)
{
   http::Cookie authCookie =
         http::secure_cookie::createSecureCookie("user-id",
                                                 username,
                                                 request,
                                                 boost::posix_time::time_duration(1, 0, 0, 0),
                                                 "/",
                                                 false);
   return authCookie.cookieHeaderValue();
}

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
