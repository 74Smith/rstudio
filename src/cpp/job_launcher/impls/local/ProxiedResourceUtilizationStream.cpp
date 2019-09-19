/*
 * ProxiedResourceUtilizationStream.cpp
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

#include "ProxiedResourceUtilizationStream.hpp"

#include <boost/algorithm/string.hpp>
#include <boost/asio.hpp>
#include <boost/bind.hpp>

#include <core/http/AsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>

#include <launcher/LauncherConfig.hpp>
#include <launcher/Util.hpp>

#include "NodeManager.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

using namespace core;

ProxiedResourceUtilizationStream::ProxiedResourceUtilizationStream(
      const boost::shared_ptr<NodeManager>& nodeManager,
      uint64_t requestId,
      const std::string& node,
      const std::string& encodedJobId,
      const std::string& username,
      OnResourceStreamDataFunc onData) :
   ResourceUtilizationStream(requestId, nodeManager->ioService(), onData),
   nodeManager_(nodeManager),
   node_(node),
   encodedJobId_(encodedJobId),
   username_(username)
{
}

Error ProxiedResourceUtilizationStream::init()
{
   // connect to the remote launcher instance's resource utilization stream for this job
   nodeManager_->connectToNode(
            node_,
            "/jobs/" + encodedJobId_ + "/resourceUtilization",
            username_,
            boost::bind(&ProxiedResourceUtilizationStream::onErrorCallback,
                        boost::weak_ptr<ProxiedResourceUtilizationStream>(shared_from_this()),
                        systemError(boost::system::errc::protocol_error,
                                    "Resource utilization stream returned unexpected non-chunked response",
                                     ERROR_LOCATION)),
            boost::bind(&ProxiedResourceUtilizationStream::onErrorCallback,
                        boost::weak_ptr<ProxiedResourceUtilizationStream>(shared_from_this()),
                        _1),
            boost::bind(&ProxiedResourceUtilizationStream::onChunkCallback,
                        boost::weak_ptr<ProxiedResourceUtilizationStream>(shared_from_this()),
                        _1, _2));

   return Success();
}

void ProxiedResourceUtilizationStream::onErrorCallback(
      const boost::weak_ptr<ProxiedResourceUtilizationStream>& weak,
      const Error& error)
{
   if (boost::shared_ptr<ProxiedResourceUtilizationStream> instance = weak.lock())
   {
      instance->onError(error);
   }
}

void ProxiedResourceUtilizationStream::onError(const Error& error)
{
   LOG_ERROR(error);

   // finish the stream
   reportMetrics(json::Object(), true);
}

bool ProxiedResourceUtilizationStream::onChunkCallback(
      const boost::weak_ptr<ProxiedResourceUtilizationStream>& weak,
      const http::Response& response,
      const std::string& chunk)
{
   if (boost::shared_ptr<ProxiedResourceUtilizationStream> instance = weak.lock())
   {
      return instance->onChunk(response, chunk);
   }

   return false;
}

bool ProxiedResourceUtilizationStream::onChunk(
      const http::Response& response,
      const std::string& chunk)
{
   if (chunk.empty())
   {
      // stream is finished
      reportMetrics(json::Object(), true);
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
         LOG_ERROR_MESSAGE("Received invalid resource stream object: " + object);
         LOG_ERROR(error);

         // close stream
         reportMetrics(json::Object(), true);
         return false;
      }

      if (val.type() != json::ObjectType)
      {
         LOG_ERROR_MESSAGE("Received invalid resource stream object: " + object);

         reportMetrics(json::Object(), true);
         return false;
      }

      json::Object metrics = val.get_obj();
      reportMetrics(metrics, false);
   }

   return true;
}

void ProxiedResourceUtilizationStream::cleanup()
{
   // nothing to do
}

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
