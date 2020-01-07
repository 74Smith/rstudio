/*
 * FrameworkCommunicator.hpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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

#ifndef LAUNCHER_IMPLS_FRAMEWORK_COMMUNICATOR_HPP
#define LAUNCHER_IMPLS_FRAMEWORK_COMMUNICATOR_HPP

#include <queue>

#include <boost/asio/io_service.hpp>
#include <boost/asio/posix/stream_descriptor.hpp>
#include <boost/thread/thread.hpp>
#include <boost/variant.hpp>

#include <launcher/Util.hpp>
#include <launcher/plugins/PluginHeartbeatTimer.hpp>
#include <launcher/plugins/PluginMessageHandler.hpp>
#include <launcher/plugins/PluginRequest.hpp>
#include <launcher/plugins/PluginResponse.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

using namespace plugins;

// used to represent acceptable request handlers
typedef boost::variant<ClusterInfoRequestHandler, SubmitJobRequestHandler, JobStateRequestHandler,
                       JobStatusRequestHandler, JobControlRequestHandler, JobOutputRequestHandler,
                       JobResourceUtilizationRequestHandler, JobNetworkRequestHandler, BootstrapRequestHandler> RequestHandler;

class IFrameworkCommunicator
{
public:
   virtual void registerRequestHandler(RequestHandler handler) = 0;
   virtual void sendResponse(const PluginResponse& response) = 0;

   boost::asio::io_service& ioService() { return ioService_; }

   virtual core::Error start() = 0;
   virtual void stop() = 0;
   virtual void waitForExit() = 0;

protected:
   boost::asio::io_service ioService_;
};

class FrameworkCommunicator : public boost::enable_shared_from_this<FrameworkCommunicator>,
                              public IFrameworkCommunicator,
                              public boost::noncopyable
{
public:
   FrameworkCommunicator(unsigned int heartbeatIntervalSeconds,
                         unsigned int numThreads,
                         boost::function<void(const core::Error& error)> onError);

   virtual ~FrameworkCommunicator() {}

   // register a request handler - must be called before call to start()
   virtual void registerRequestHandler(RequestHandler handler);

   // write a response back to the framework
   virtual void sendResponse(const PluginResponse& response);

   // start/stop communicator
   virtual core::Error start();
   virtual void stop();
   virtual void waitForExit();

private:
   struct RequestHandlerTypeVisitor : public boost::static_visitor<int>
   {
      int operator()(const BootstrapRequestHandler&) const { return RequestType::BootstrapRequest; }
      int operator()(const ClusterInfoRequestHandler&) const { return RequestType::ClusterInfoRequest; }
      int operator()(const SubmitJobRequestHandler&) const { return RequestType::SubmitJobRequest; }
      int operator()(const JobStateRequestHandler&) const { return RequestType::JobStateRequest; }
      int operator()(const JobStatusRequestHandler&) const { return RequestType::JobStatusRequest; }
      int operator()(const JobControlRequestHandler&) const { return RequestType::JobControlRequest; }
      int operator()(const JobOutputRequestHandler&) const { return RequestType::JobOutputRequest; }
      int operator()(const JobResourceUtilizationRequestHandler&) const
      {
         return RequestType::JobResourceUtilizationRequest;
      }
      int operator()(const JobNetworkRequestHandler&) const { return RequestType::JobNetworkRequest; }
   };

   struct RequestHandlerCallbackVisitor : public boost::static_visitor<>
   {
      RequestHandlerCallbackVisitor(const boost::shared_ptr<PluginRequest>& request) :
         request(request) {}

      void operator()(const BootstrapRequestHandler&);
      void operator()(const ClusterInfoRequestHandler&);
      void operator()(const SubmitJobRequestHandler&);
      void operator()(const JobStateRequestHandler&);
      void operator()(const JobStatusRequestHandler&);
      void operator()(const JobControlRequestHandler&);
      void operator()(const JobOutputRequestHandler&);
      void operator()(const JobResourceUtilizationRequestHandler&);
      void operator()(const JobNetworkRequestHandler&);

      void logEmptyRequestHandler(const std::string& type);

      boost::shared_ptr<PluginRequest> request;
   };

   unsigned int heartbeatIntervalSeconds_;
   unsigned int numThreads_;
   boost::function<void(const core::Error& error)> onError_;

   std::vector<boost::shared_ptr<boost::thread> > threads_;

   PluginMessageHandler messageHandler_;

   boost::asio::posix::stream_descriptor stdinStream_;
   boost::asio::posix::stream_descriptor stdoutStream_;
   char stdinBuff_[1024];
   std::queue<std::string> writeBuffer_;

   bool running_;
   boost::mutex mutex_;

   boost::shared_ptr<PluginHeartbeatTimer> heartbeatTimer_;

   typedef std::map<int, RequestHandler> RequestHandlerMap;
   RequestHandlerMap requestHandlers_;

   void startThreads();
   void runServiceThread();
   void startHeartbeating();
   void beginReadStdIn();
   void writeNext(const boost::unique_lock<boost::mutex>& lock);
   core::Error parseMessage(const std::string& message,
                            boost::shared_ptr<PluginRequest>* pOutRequest);
   void notifyRequestReceived(const boost::shared_ptr<plugins::PluginRequest>& request);
   void reportError(const core::Error& error);

   WEAK_CALLBACK_DECL(FrameworkCommunicator, onWrite, const boost::system::error_code&, ec);
   WEAK_CALLBACK_DECL(FrameworkCommunicator, onMessage, const std::string&, message);
   WEAK_CALLBACK_DECL(FrameworkCommunicator, onSendHeartbeatTimer);
   WEAK_CALLBACK_DECL(FrameworkCommunicator,
                      onStdin,
                      const boost::system::error_code&, error,
                      size_t, bytesRead);
};

} // namespace impl
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_FRAMEWORK_COMMUNICATOR_HPP
