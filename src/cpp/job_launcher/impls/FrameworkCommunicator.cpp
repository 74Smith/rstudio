/*
 * FrameworkCommunicator.cpp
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

#include <impls/FrameworkCommunicator.hpp>

#include <string>

#include <boost/asio.hpp>
#include <boost/foreach.hpp>

#include <core/json/JsonRpc.hpp>
#include <core/Log.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/Thread.hpp>

#include <launcher/Util.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

using namespace core;
using namespace plugins;

FrameworkCommunicator::FrameworkCommunicator(unsigned int heartbeatIntervalSeconds,
                                             unsigned int numThreads,
                                             boost::function<void(const core::Error& error)> onError) :
   heartbeatIntervalSeconds_(heartbeatIntervalSeconds), numThreads_(numThreads), onError_(onError),
   stdinStream_(ioService_, STDIN_FILENO), stdoutStream_(ioService_, STDOUT_FILENO),
   running_(false)
{
}

Error FrameworkCommunicator::start()
{
   LOCK_MUTEX(mutex_)
   {
      startThreads();

      beginReadStdIn();

      startHeartbeating();

      running_ = true;
   }
   END_LOCK_MUTEX

   return Success();
}

void FrameworkCommunicator::startThreads()
{
   for (unsigned int i = 0; i < numThreads_; ++i)
   {
      // run the thread
      boost::shared_ptr<boost::thread> pThread(
               new boost::thread(&FrameworkCommunicator::runServiceThread, shared_from_this()));

      // add to list of threads
      threads_.push_back(pThread);
   }
}

void FrameworkCommunicator::runServiceThread()
{
   // create a work item to ensure that we do not exit when we run out
   // of callbacks to run - we want to keep running until explicitly stopped
   boost::asio::io_service::work work(ioService_);

   ioService_.run();
}

void FrameworkCommunicator::startHeartbeating()
{
   heartbeatTimer_.reset(
            new PluginHeartbeatTimer(ioService_,
               heartbeatIntervalSeconds_,
               boost::bind(&FrameworkCommunicator::onSendHeartbeatTimerCallback,
                           boost::weak_ptr<FrameworkCommunicator>(
                              boost::static_pointer_cast<FrameworkCommunicator>(shared_from_this())))));
   heartbeatTimer_->start();
}

void FrameworkCommunicator::registerRequestHandler(RequestHandler handler)
{
   BOOST_ASSERT(!running_);

   int messageType = boost::apply_visitor(RequestHandlerTypeVisitor(), handler);
   requestHandlers_.insert({messageType, handler});
}

void FrameworkCommunicator::stop()
{
   LOCK_MUTEX(mutex_)
   {
      if (!running_)
         return;

      LOG_INFO_MESSAGE("Stopping FrameworkCommunicator");

      // stop heartbeating
      heartbeatTimer_->stop();

      // close our read/write streams, canceling any pending reads/writes
      stdinStream_.close();
      stdoutStream_.close();

      // stop our io_service
      ioService_.stop();

      running_ = false;
   }
   END_LOCK_MUTEX
}

void FrameworkCommunicator::waitForExit()
{
   BOOST_FOREACH(const boost::shared_ptr<boost::thread>& thread, threads_)
   {
      thread->join();
   }
}

void FrameworkCommunicator::onSendHeartbeatTimer()
{
   sendResponse(HeartbeatResponse());
}

void FrameworkCommunicator::beginReadStdIn()
{
   return stdinStream_.async_read_some(
            boost::asio::buffer(stdinBuff_, 1024),
            boost::bind(&FrameworkCommunicator::onStdinCallback,
                        boost::weak_ptr<FrameworkCommunicator>(
                           boost::static_pointer_cast<FrameworkCommunicator>(shared_from_this())),
                        boost::asio::placeholders::error,
                        _2));
}

void FrameworkCommunicator::onStdin(const boost::system::error_code& ec,
                                    size_t bytesRead)
{
   // if we were aborted, simply return as we should not be reading anymore
   if (ec == boost::asio::error::operation_aborted) return;

   if (ec)
   {
      // there was a problem reading -
      // this likely indicates that the framework has closed its write pipe
      reportError(systemError(ec.value(), "Could not read from stdin", ERROR_LOCATION));
      return;
   }

   std::vector<std::string> messages;
   Error error;

   // we lock here to ensure that whichever thread executes this callback
   // has the latest view of our message handler member
   LOCK_MUTEX(mutex_)
   {
      error = messageHandler_.handleBytes(stdinBuff_, bytesRead, &messages);
   }
   END_LOCK_MUTEX

   if (error)
   {
      // if an error occurs, that means either the framework is sending us garbage
      // or we are not coded properly to handle it (perhaps a version mismatch?)
      reportError(error);
      return;
   }

   // post to the io_service to parse messages into objects
   // no ordering of messages is guaranteed as that is not necessary (each message is "stateless")
   // parsing is done on the thread pool because it is an expensive operation
   BOOST_FOREACH(const std::string& message, messages)
   {
      ioService_.post(boost::bind(&FrameworkCommunicator::onMessageCallback,
                                  boost::weak_ptr<FrameworkCommunicator>(
                                     boost::static_pointer_cast<FrameworkCommunicator>(shared_from_this())),
                                  message));
   }

   // keep reading stdin
   beginReadStdIn();
}

void FrameworkCommunicator::onMessage(const std::string& message)
{
   boost::shared_ptr<PluginRequest> request;

   Error error = parseMessage(message, &request);
   if (error)
   {
      reportError(error);
      return;
   }

   notifyRequestReceived(request);
}

Error FrameworkCommunicator::parseMessage(const std::string &message,
                                          boost::shared_ptr<PluginRequest>* pOutRequest)
{
   json::Value val;
   if (val.parse(message) || !(val.isObject()))
   {
      Error err = systemError(boost::system::errc::protocol_error,
                              "Received malformed framework message: " + message,
                              ERROR_LOCATION);

      return err;
   }

   boost::shared_ptr<PluginRequest> request = PluginRequest::fromJson(val.getObject());
   if (!request)
   {
      Error err = systemError(boost::system::errc::protocol_error,
                              "Could not deserialize framework message: " + message,
                              ERROR_LOCATION);

      return err;
   }

   if (!request->isValid())
   {
      Error err = systemError(boost::system::errc::protocol_error,
                              "Received invalid framework message: " + message,
                              ERROR_LOCATION);

      return err;
   }

   *pOutRequest = request;
   return Success();
}

void FrameworkCommunicator::notifyRequestReceived(const boost::shared_ptr<PluginRequest>& request)
{
   int messageType = request->messageType();

   // if this is a heartbeat, do nothing
   // we do not care if the framework is properly heartbeating because our life
   // is directly tied to its, and it is the master process
   if (messageType == RequestType::Heartbeat)
      return;

   RequestHandlerMap::const_iterator iter = requestHandlers_.find(messageType);
   if (iter == requestHandlers_.end())
   {
      // the request has no handler, thus it is not supported
      // send back a RequestNotSupported error
      util::debugLog([&](){ return "Received request for type " +
                                  safe_convert::numberToString(messageType) +
                                  " with no registered handler"; });

      ErrorResponse errorResponse(request->requestId, 0,
                                  ResponseError::RequestNotSupported, "Request not supported");
      sendResponse(errorResponse);

      return;
   }

   const RequestHandler& handler = iter->second;

   // visit the handler with the correct request type
   RequestHandlerCallbackVisitor visitor(request);
   boost::apply_visitor(visitor, handler);
}

void
FrameworkCommunicator::
RequestHandlerCallbackVisitor::operator()(const BootstrapRequestHandler& handler)
{
   if (!handler)
      logEmptyRequestHandler("BootstrapRequest");
   else
      handler(boost::static_pointer_cast<BootstrapRequest>(request));
}

void
FrameworkCommunicator::
RequestHandlerCallbackVisitor::operator()(const ClusterInfoRequestHandler& handler)
{
   if (!handler)
      logEmptyRequestHandler("ClusterInfoRequest");
   else
      handler(boost::static_pointer_cast<ClusterInfoRequest>(request));
}

void
FrameworkCommunicator::
RequestHandlerCallbackVisitor::operator()(const SubmitJobRequestHandler& handler)
{
   if (!handler)
      logEmptyRequestHandler("SubmitJobRequest");
   else
      handler(boost::static_pointer_cast<SubmitJobRequest>(request));
}

void
FrameworkCommunicator::
RequestHandlerCallbackVisitor::operator()(const JobStateRequestHandler& handler)
{
   if (!handler)
      logEmptyRequestHandler("JobStateRequest");
   else
      handler(boost::static_pointer_cast<JobStateRequest>(request));
}

void
FrameworkCommunicator::
RequestHandlerCallbackVisitor::operator()(const JobStatusRequestHandler& handler)
{
   if (!handler)
      logEmptyRequestHandler("JobStatusRequest");
   else
      handler(boost::static_pointer_cast<JobStatusRequest>(request));
}

void
FrameworkCommunicator::
RequestHandlerCallbackVisitor::operator()(const JobControlRequestHandler& handler)
{
   if (!handler)
      logEmptyRequestHandler("JobControlRequest");
   else
      handler(boost::static_pointer_cast<JobControlRequest>(request));
}

void
FrameworkCommunicator::
RequestHandlerCallbackVisitor::operator()(const JobOutputRequestHandler& handler)
{
   if (!handler)
      logEmptyRequestHandler("JobOutputRequest");
   else
      handler(boost::static_pointer_cast<JobOutputRequest>(request));
}

void
FrameworkCommunicator::
RequestHandlerCallbackVisitor::operator()(const JobResourceUtilizationRequestHandler& handler)
{
   if (!handler)
      logEmptyRequestHandler("JobResourceUtilizationRequest");
   else
      handler(boost::static_pointer_cast<JobResourceUtilizationRequest>(request));
}

void
FrameworkCommunicator::
RequestHandlerCallbackVisitor::operator()(const JobNetworkRequestHandler& handler)
{
   if (!handler)
      logEmptyRequestHandler("JobNetworkRequestHandler");
   else
      handler(boost::static_pointer_cast<JobNetworkRequest>(request));
}

void FrameworkCommunicator::
RequestHandlerCallbackVisitor::logEmptyRequestHandler(const std::string& type)
{
   util::debugLog([&](){ return "Received request of type " + type +
                                " with empty registered handler"; });
}

void FrameworkCommunicator::sendResponse(const PluginResponse &response)
{
   // serialize message
   std::string message = response.data.write();
   util::debugLog([&]{return "Queueing response: " + message;});

   // format message
   std::string payload = PluginMessageHandler::formatMessage(message);

   // acquire mutex for writing (writes must not be interleaved)
   boost::unique_lock<boost::mutex> lock(mutex_);

   if (!running_) return;

   bool beginWriting = writeBuffer_.empty();
   writeBuffer_.push(payload);

   if (beginWriting)
      writeNext(lock);
}

void FrameworkCommunicator::writeNext(const boost::unique_lock<boost::mutex>& lock)
{
   // requires prior synchronization
   BOOST_ASSERT(lock.owns_lock());

   if (!running_ || writeBuffer_.empty()) return;

   const std::string& dataStr = writeBuffer_.front();

   std::vector<boost::asio::const_buffer> buffers;
   buffers.emplace_back(dataStr.c_str(), dataStr.size());

   boost::asio::async_write(
            stdoutStream_,
            buffers,
            boost::bind(&FrameworkCommunicator::onWriteCallback,
                        boost::weak_ptr<FrameworkCommunicator>(
                           boost::static_pointer_cast<FrameworkCommunicator>(shared_from_this())),
                        boost::asio::placeholders::error));
}

void FrameworkCommunicator::onWrite(const boost::system::error_code& ec)
{
   if (ec == boost::asio::error::operation_aborted) return;

   if (ec)
   {
      // could not write - something is wrong with the connection
      reportError(systemError(ec.value(), "Could not write to stdout", ERROR_LOCATION));
      return;
   }

   boost::unique_lock<boost::mutex> lock(mutex_);

   // free the message that was just written
   // we do this here because the message has to exist in memory
   // for the entire duration of the asynchronous write
   writeBuffer_.pop();

   // reset outgoing heartbeat timer
   heartbeatTimer_->sentHeartbeat();

   // continue writing until our buffer is empty
   writeNext(lock);
}

void FrameworkCommunicator::reportError(const Error& error)
{
   // we stop the communicator first because all errors are considered fatal
   stop();

   // report the error
   if (onError_)
      onError_(error);
}

} // namespace impls
} // namespace job_launcher
} // namespace rstudio
