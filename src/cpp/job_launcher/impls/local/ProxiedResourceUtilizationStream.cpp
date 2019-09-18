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

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

using namespace core;

ProxiedResourceUtilizationStream::ProxiedResourceUtilizationStream(
      uint64_t requestId,
      const std::vector<std::string>& ipAddresses,
      const std::string& encodedJobId,
      boost::asio::io_service& ioService,
      OnResourceStreamDataFunc onData) :
   ResourceUtilizationStream(requestId, ioService, onData),
   encodedJobId_(encodedJobId)
{
   // convert the vector into a list
   std::copy(ipAddresses.begin(), ipAddresses.end(), std::back_inserter(ipAddresses_));
}

Error ProxiedResourceUtilizationStream::init()
{
   // connect to the remote launcher instance
   connectToStream();
   return Success();
}

void ProxiedResourceUtilizationStream::connectToStream()
{
   boost::shared_ptr<http::IAsyncClient> pClient;
   const std::string& address = ipAddresses_.front();

   if (config().enableSsl())
   {
      pClient = boost::make_shared<http::TcpIpAsyncClientSsl>(ioService_,
                                                              address,
                                                              config().port(),
                                                              true);
   }
   else
   {
      pClient = boost::make_shared<http::TcpIpAsyncClient>(ioService_,
                                                           address,
                                                           config().port());
   }

   std::string uri = "/jobs/" + encodedJobId_ + "/resourceUtilization";

   pClient->request().setHost(address);
   pClient->request().setUri(uri);

   pClient->execute(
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
   util::debugError(error);

   // pop the failed IP address from the list
   ipAddresses_.pop_front();

   if (ipAddresses_.empty())
   {
      LOG_ERROR_MESSAGE("Could not connect to remote resource utilization stream for job: " + encodedJobId_);

      // finish the stream
      reportMetrics(json::Object(), true);
   }
   else
   {
      // keep trying to connect with the remaining IP addresses
      connectToStream();
   }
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
}

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
