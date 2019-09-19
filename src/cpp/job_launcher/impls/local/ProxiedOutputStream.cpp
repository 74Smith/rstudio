/*
 * ProxiedOutputStream.cpp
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

#include "ProxiedOutputStream.hpp"

#include <boost/asio.hpp>
#include <boost/bind.hpp>

#include <impls/ProcessSpawning.hpp>
#include <launcher/plugins/PluginRequest.hpp>

#include "NodeManager.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

using namespace core;

ProxiedOutputStream::ProxiedOutputStream(const boost::shared_ptr<NodeManager>& nodeManager,
                                         const std::string& node,
                                         int outputType,
                                         const std::string& encodedJobId,
                                         const std::string& username,
                                         OnOutputStreamDataFunc onData,
                                         OnOutputStreamErrorFunc onError) :
   OutputStream(onData, onError),
   node_(node),
   outputType_(outputType),
   encodedJobId_(encodedJobId),
   username_(username)
{
}

Error ProxiedOutputStream::init()
{
   // determine the output type we need to request for the stream
   std::string outputParam;
   switch (outputType_)
   {
      case plugins::JobOutputType::Stdout:
         outputParam = "?type=stdout";
         break;
      case plugins::JobOutputType::Stderr:
         outputParam = "?type=stderr";
         break;
   }

   // connect to the remote launcher instance's output stream for this job
   nodeManager_->connectToNode(
            node_,
            "/jobs/" + encodedJobId_ + "/output" + outputParam,
            username_,
            boost::bind(&ProxiedOutputStream::onErrorCallback,
                        boost::weak_ptr<ProxiedOutputStream>(shared_from_this()),
                        systemError(boost::system::errc::protocol_error,
                                    "Output stream returned unexpected non-chunked response",
                                     ERROR_LOCATION)),
            boost::bind(&ProxiedOutputStream::onErrorCallback,
                        boost::weak_ptr<ProxiedOutputStream>(shared_from_this()),
                        _1),
            boost::bind(&ProxiedOutputStream::onChunkCallback,
                        boost::weak_ptr<ProxiedOutputStream>(shared_from_this()),
                        _1, _2));

   return Success();
}

void ProxiedOutputStream::onErrorCallback(
      const boost::weak_ptr<ProxiedOutputStream>& weak,
      const Error& error)
{
   if (boost::shared_ptr<ProxiedOutputStream> instance = weak.lock())
   {
      instance->onError(error);
   }
}

void ProxiedOutputStream::onError(const Error& error)
{
   LOG_ERROR(error);
   onError_();
}

bool ProxiedOutputStream::onChunkCallback(
      const boost::weak_ptr<ProxiedOutputStream>& weak,
      const http::Response& response,
      const std::string& chunk)
{
   if (boost::shared_ptr<ProxiedOutputStream> instance = weak.lock())
   {
      return instance->onChunk(response, chunk);
   }

   return false;
}

bool ProxiedOutputStream::onChunk(
      const http::Response& response,
      const std::string& chunk)
{
   if (chunk.empty())
   {
      // stream is finished
      completeStream();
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
         LOG_ERROR_MESSAGE("Received invalid output stream object for job " + encodedJobId_ +
                           " : " + object);
         LOG_ERROR(error);

         // close stream
         completeStream();
         return false;
      }

      if (val.type() != json::ObjectType)
      {
         LOG_ERROR_MESSAGE("Received invalid output stream object: for job " +
                           encodedJobId_ + " : " + object);
         completeStream();
         return false;
      }

      json::Object output = val.get_obj();

      // deliver this object as-is except add the correct sequence ID
      output["seqId"] = getNextSeqId();
      onData_(output, false);
   }

   return true;
}

void ProxiedOutputStream::cleanup()
{
   // nothing to do
}

void ProxiedOutputStream::endStream()
{
   // nothing to do
}

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
