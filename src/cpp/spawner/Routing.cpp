/*
 * Routing.cpp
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

#include <boost/asio.hpp>
#include <boost/algorithm/string.hpp>
#include <boost/bind.hpp>
#include <boost/foreach.hpp>

#include <core/http/Util.hpp>
#include <core/Thread.hpp>

#include <spawner/Routing.hpp>

namespace rstudio {
namespace spawner {

using namespace rstudio::core;
using namespace rstudio::core::http;
namespace json = core::rapid_json;

ConnectionContext::ConnectionContext(const boost::shared_ptr<core::http::AsyncConnection>& connection,
                                     const std::string& user, uint64_t id,
                                     std::atomic<unsigned int>& connectionCount) :
   connection_(connection), user_(user), id_(id), connectionCount_(connectionCount), closed_(false),
   writeState_(WriteState::Initial)
{
  // increment connection counter
  connectionCount_.fetch_add(1);
}

ConnectionContext::~ConnectionContext()
{
  // decrement connection counter
  connectionCount_.fetch_sub(1);
}

void ConnectionContext::setConnectionClosedCallback(boost::function<void(void)> onClose)
{
   onClose_ = onClose;

   // attempt to read from the socket
   // at this point the client should not be transferring anymore data,
   // but we'll just keep reading (and discarding) the data until we get conn close errors
   boost::asio::mutable_buffers_1 buffer(readBuff_, 1);
   connection_->asyncReadSome(buffer, boost::bind(&ConnectionContext::onRead,
                                                  shared_from_this(), _1, _2));
}

void ConnectionContext::onRead(const boost::system::error_code& ec, size_t read)
{
   if (!ec)
   {
      // keep reading until there is a problem
      boost::asio::mutable_buffers_1 buffer(readBuff_, 1);
      connection_->asyncReadSome(buffer, boost::bind(&ConnectionContext::onRead,
                                                     shared_from_this(), _1, _2));
      return;
   }

   closed_ = true;

   // we assume all read errors mean the socket is closed
   // invoke the close handler
   if (onClose_)
   {
      onClose_();
      onClose_ = boost::function<void(void)>();

      // destruct the functor to release any bound variables as they are no longer necessary
      onClose_.clear();
   }
}

void ConnectionContext::writeStreamResponse(const json::Value& json, int statusCode,
                                           const std::string& contentType)
{
   writeStreamResponseImpl(json::write(json) + "\n", statusCode, contentType);
}

void ConnectionContext::writeStreamResponse(const std::string& output, int statusCode,
                                            const std::string& contentType)
{
   writeStreamResponseImpl(output, statusCode, contentType);
}

void ConnectionContext::endStream()
{
   writeStreamResponseImpl(std::string());
}

void ConnectionContext::writeStreamResponseImpl(const std::string& rawData, int statusCode,
                                                const std::string& contentType)
{
   bool beginWriting = false;

   boost::unique_lock<boost::mutex> lock(mutex_);

   if (closed_) return;

   if (writeState_ == WriteState::Initial)
   {
      Response& response = connection_->response();
      response.setNoCacheHeaders();
      if (response.contentType().empty())
          response.setContentType(contentType) ;

      // set chunked encoding
      response.setHeader(kTransferEncoding, kChunkedTransferEncoding);

      response.setStatusCode(statusCode);
      connection_->writeResponseHeaders(boost::bind(&ConnectionContext::onWrite,
                                                    shared_from_this(),
                                                    boost::asio::placeholders::error));

      writeState_ = WriteState::SendingHeaders;
   }

   // only begin writing if we have already sent the headers and we
   // are not in the middle of sending them - we must not interleave
   // writes, or data could be sent incorrectly
   beginWriting = writeBuffer_.empty() && writeState_ == WriteState::HeadersSent;
   writeBuffer_.push(http::util::formatMessageAsHttpChunk(rawData));

   if (beginWriting)
      writeNext(lock);
}

void ConnectionContext::onWrite(const boost::system::error_code& ec)
{
   boost::unique_lock<boost::mutex> lock(mutex_);

   if (ec)
   {
      // could not write - something is wrong with the connection - close it
      connection_->close();
      return;
   }

   if (closed_) return;

   if (writeState_ == WriteState::SendingHeaders)
      writeState_ = WriteState::HeadersSent;
   else
   {
      // free the message that was just written
      // we do this here because the message has to exist in memory
      // for the entire duration of the asynchronous write
      writeBuffer_.pop();
   }

   if (writeState_ == WriteState::SendingLastChunk)
   {
      writeState_ = WriteState::LastChunkSent;
      connection_->close();
      return;
   }

   writeNext(lock);
}

bool isFinalChunk(const std::string& chunk)
{
   return chunk == "0\r\n\r\n";
}

void ConnectionContext::writeNext(const boost::unique_lock<boost::mutex>& lock)
{
   // requires prior synchronization
   BOOST_ASSERT(lock.owns_lock());

   if (closed_ || writeBuffer_.empty()) return;

   const std::string& dataStr = writeBuffer_.front();
   if (isFinalChunk(dataStr))
      writeState_ = WriteState::SendingLastChunk;

   std::vector<boost::asio::const_buffer> buffers;
   buffers.emplace_back(dataStr.c_str(), dataStr.size());

   connection_->asyncWrite(buffers,
                           boost::bind(&ConnectionContext::onWrite,
                                       shared_from_this(),
                                       boost::asio::placeholders::error));
}

void PathParams::insert(const std::string& key, const std::string& value)
{
   params_.insert(std::make_pair(key, value));
}

std::string PathParams::getParam(const std::string& key) const
{
   PathParamsMap::const_iterator iter = params_.find(key);
   if (iter == params_.end()) return std::string();

   return iter->second;
}

bool RestUri::requestUriMatches(const RestUri& requestUri,
                                PathParams* pOutParams) const
{
   if (requestUri.segments_.size() != segments_.size() || requestUri.method_ != method_) return false;

   for (size_t i = 0; i < requestUri.segments_.size(); ++i)
   {
      const RestUriSegment& requestSegment = requestUri.segments_.at(i);
      const RestUriSegment& ourSegment = segments_.at(i);

      // only check that the static portions of the uri match
      if (!ourSegment.isUriParam())
      {
         if (!boost::iequals(requestSegment.segment(), ourSegment.segment()))
            return false;
      }
      else
      {
         // if this is a variable, create a new entry in PathParams to hold it
         pOutParams->insert(ourSegment.paramName(), requestSegment.segment());
      }
   }

   return true;
}

void RestUri::parseUriSegments(const std::string& uri)
{
   std::vector<std::string> parts;
   boost::algorithm::split(parts, uri, boost::is_any_of("/"));

   BOOST_FOREACH(const std::string& part, parts)
   {
      if (part.empty()) continue;
      segments_.push_back(RestUriSegment(part));

      if (segments_.back().isUriParam())
         containsUriParams_ = true;
   }
}

// note return value is dumbed down to AsyncRestUriHandlerFunction in both static and dynamic cases
// this allows the caller to not have to care about what type of URI the incoming request is
AsyncRestUriHandlerFunction
RestUriHandlers::handlerFor(const std::string& method, const std::string& uri, int version) const
{
   // check for the endpoint handler in the static endpoints map first
   std::string mapKey = method + "." + uri;
   boost::algorithm::to_lower(mapKey);
   StaticEndpointMap::const_iterator staticIter = staticEndpoints_.find(mapKey);
   if (staticIter != staticEndpoints_.end())
   {
      const std::vector<StaticRestUriHandler>& handlers = staticIter->second;
      return getHandlerForVersion(handlers, version);
   }

   // no static handler is registered for the request, so find a dynamic one
   RestUri requestUri(uri, method);
   int numSegments = requestUri.uriSegments().size();
   DynamicEndpointMap::const_iterator dynamicIter = dynamicEndpoints_.find(numSegments);
   if (dynamicIter == dynamicEndpoints_.end()) return AsyncRestUriHandlerFunction();

   const SegmentMap& map = dynamicIter->second;
   PathParams params;
   BOOST_FOREACH(const SegmentMap::value_type& pair, map)
   {
      const RestUri& registeredUri = pair.first;
      if (registeredUri.requestUriMatches(requestUri, &params))
      {
         const std::vector<DynamicRestUriHandler>& handlers = pair.second;
         AsyncDynamicRestUriHandlerFunction func = getHandlerForVersion(handlers, version);

         // bind path params to the function invocation
         return boost::bind(func, _1, params);
      }
   }

   // if we still haven't found an appropriate handler, return an empty one
   return AsyncRestUriHandlerFunction();
}

template <typename T>
T
RestUriHandlers::getHandlerForVersion(const std::vector<RestUriHandler<T> >& handlers, int version) const
{
   if (version == 0 || handlers.back().handler().versionNumber() < version)
      return handlers.back().handler().endpointHandler(); // return latest version of endpoint handler

   BOOST_FOREACH(const RestUriHandler<T>& handler, handlers)
   {
      if (handler.handler().versionNumber() == version)
         return handler.handler().endpointHandler();
   }

   return T();
}

void RestUriHandlers::addStatic(const StaticRestUriHandler& handler)
{
   // this is achieved by doing a very simple map looking on the endpoint itself
   // this is not possible when path parameters are involved, so statc and dynamic
   // implementations are separated out

   // construct the endpoint key by concatting the method and endpoint
   std::string mapKey = handler.uri().method() + "." + handler.uri().uri();
   boost::algorithm::to_lower(mapKey);
   StaticEndpointMap::iterator iter = staticEndpoints_.find(mapKey);
   if (iter == staticEndpoints_.end())
   {
      // create new list of RestUriHandlers
      std::vector<StaticRestUriHandler> uriHandlers;
      uriHandlers.push_back(handler);
      staticEndpoints_.insert(std::make_pair(mapKey, uriHandlers));
   }
   else
   {
      // modify existing endpoint list in-place
      std::vector<StaticRestUriHandler>& uriHandlers = iter->second;
      uriHandlers.push_back(handler);
      std::sort(uriHandlers.begin(), uriHandlers.end());
   }
}

void RestUriHandlers::addDynamic(const DynamicRestUriHandler& handler)
{
   // separate implementation than static, since there are variables in play in the path
   // we first break up the uri into segment sizes and store each segment size separately
   // then, each uri is looped over linearly to find a match
   int segments = handler.uri().uriSegments().size();

   DynamicEndpointMap::iterator iter = dynamicEndpoints_.find(segments);
   if (iter == dynamicEndpoints_.end())
   {
      // create new segment map
      SegmentMap map;
      std::vector<DynamicRestUriHandler> handlers;
      handlers.push_back(handler);
      map.insert(std::make_pair(handler.uri(), handlers));
      dynamicEndpoints_.insert(std::make_pair(segments, map));
   }
   else
   {
      // modify existing segment map
      SegmentMap& map = iter->second;
      SegmentMap::iterator segmentIter = map.find(handler.uri());
      if (segmentIter == map.end())
      {
         // create new list of handlers
         std::vector<DynamicRestUriHandler> handlers;
         handlers.push_back(handler);
         map.insert(std::make_pair(handler.uri(), handlers));
      }
      else
      {
         // modify handlers in-place
         std::vector<DynamicRestUriHandler>& handlers = segmentIter->second;
         handlers.push_back(handler);
      }
   }
}


} // namespace spawner
} // namespace rstudio
