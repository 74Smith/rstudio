/*
 * FrameworkCommunicator.hpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#ifndef SPAWNER_IMPLS_FRAMEWORK_COMMUNICATOR_HPP
#define SPAWNER_IMPLS_FRAMEWORK_COMMUNICATOR_HPP

#include <boost/asio/io_service.hpp>
#include <boost/asio/posix/stream_descriptor.hpp>
#include <boost/thread/thread.hpp>

#include <spawner/plugins/PluginHeartbeatTimer.hpp>
#include <spawner/plugins/PluginMessageHandler.hpp>
#include <spawner/plugins/PluginRequest.hpp>

namespace rstudio {
namespace spawner {
namespace impls {

using namespace plugins;

// used to represent acceptable request handlers
typedef boost::variant<ClusterInfoRequestHandler, SubmitJobRequestHandler, JobStateRequestHandler,
                       JobStatusRequestHandler, JobControlRequestHandler, JobOutputRequestHandler,
                       JobResourceUtilizationRequestHandler> RequestHandler;

// singleton
class FrameworkCommunicator;
boost::shared_ptr<FrameworkCommunicator> frameworkCommunicator();

class FrameworkCommunicator :
      boost::noncopyable, public boost::enable_shared_from_this<FrameworkCommunicator>
{
public:
   FrameworkCommunicator(unsigned int numThreads,
                         boost::function<void(const core::Error& error)> onError);

   // register a request handler - must be called before call to start()
   void registerRequestHandler(RequestHandler handler);

   core::Error start();
   void stop();

private:
   unsigned int numThreads_;
   boost::function<void(const core::Error& error)> onError_;

   boost::asio::io_service ioService_;
   std::vector<boost::shared_ptr<boost::thread> > threads_;

   PluginMessageHandler messageHandler_;

   boost::asio::posix::stream_descriptor stdinStream_;
   boost::asio::posix::stream_descriptor stdoutStream_;
   char stdinBuff_[1024];

   bool running_;
   boost::mutex mutex_;

   boost::shared_ptr<PluginHeartbeatTimer> heartbeatTimer_;

   void startThreads();
   void runServiceThread();
   void startHeartbeating();

   void onSendHeartbeatTimer();

   void beginReadStdIn();
   void onStdin(const boost::system::error_code& error, size_t bytesRead);

   void onMessage(const std::string& message);
   core::Error parseMessage(const std::string& message,
                            boost::shared_ptr<PluginRequest>* pOutRequest);
   void notifyRequestReceived(const boost::shared_ptr<plugins::PluginRequest>& request);

   void reportError(const core::Error& error);

};

} // namespace impl
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_IMPLS_FRAMEWORK_COMMUNICATOR_HPP
