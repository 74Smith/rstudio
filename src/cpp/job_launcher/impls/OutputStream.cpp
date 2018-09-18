/*
 * OutputStream.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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
#include <boost/bind.hpp>

#include <core/Thread.hpp>

#include <impls/OutputStream.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

using namespace core;
using namespace core::system;
namespace json = rapid_json;

OutputStream::OutputStream(OnOutputStreamDataFunc onData, OnOutputStreamErrorFunc onError) :
   onData_(onData), onError_(onError), nextSeqId_(1), cleanedUp_(false)
{
}

void OutputStream::reportOutput(ProcessOutputType outputType, const std::string& output)
{
   json::Object response;

   switch (outputType)
   {
      case ProcessOutputType::Stdout:
         response["outputType"] = "stdout";
         break;
      case ProcessOutputType::Stderr:
         response["outputType"] = "stderr";
         break;
      case ProcessOutputType::Mixed:
         response["outputType"] = "mixed";
         break;
   }

   response["output"] = output;
   response["seqId"] = getNextSeqId();

   onData_(response, false);
}

bool OutputStream::removeRequestId(uint64_t requestId)
{
   // OutputStream is not a multi-stream, meaning it can only have one request associated with it
   // this is because each stream needs to start from the beginning of the file output, therefore
   // streams cannot be aggregated (since every request starts at a different period in time)
   // this method is left here for generic stream canceling capability -
   // invoking this method simply stops this stream completely

   // ensure we only call the cleanup function once
   LOCK_MUTEX(mutex_)
   {
      if (cleanedUp_)
         return true;

      cleanup();
      cleanedUp_ = true;
   }
   END_LOCK_MUTEX

   // return to indicate that we can be freed
   return true;
}

void OutputStream::completeStream()
{
   // report with an empty object (no output or type)
   json::Object response;
   response["seqId"] = getNextSeqId();

   onData_(response, true);
}

uint64_t OutputStream::getNextSeqId()
{
   return nextSeqId_.fetch_add(1);
}

} // namespace impls
} // namespace job_launcher
} // namespace rstudio
