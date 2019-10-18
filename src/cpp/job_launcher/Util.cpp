/*
 * Util.cpp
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

#include <launcher/Util.hpp>

#include <boost/format.hpp>

#include <core/system/Crypto.hpp>
#include <core/Log.hpp>

#include <launcher/Routing.hpp>

namespace rstudio {
namespace job_launcher {
namespace util {

void debugLog(const boost::function<std::string()>& func)
{
   LOG_DEBUG_ACTION(func);
}

void debugLog(const boost::shared_ptr<RoutingConnectionContext>& context, const boost::function<std::string()>& func)
{
   LOG_DEBUG_ACTION([=]()
   {
      // construct context information to log
      std::string contextStr = (boost::format("[%1%][%2%]") % context->id() % context->user().effectiveUser()).str();
      std::string logStr = contextStr + " " + func();
      return logStr;
   });
}

void debugError(const core::Error& error)
{
   std::ostringstream os;
   core::log::writeError(error, os);

   LOG_DEBUG_MESSAGE(os.str());
}

bool encodeJobId(const std::string& cluster, const std::string& jobId, std::string* pEncoded)
{
   // construct the combined job-id string
   std::string id = cluster + ":" + jobId;

   // base-64 encode the id
   std::vector<unsigned char> data;
   std::copy(id.begin(), id.end(), std::back_inserter(data));

   core::Error error = core::system::crypto::base64Encode(data, pEncoded);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   // change the base-64 character '/'
   // to something that is URL friendly
   boost::replace_all(*pEncoded, "/", "-");

   return true;
}

bool decodeJobId(const std::string& jobId, std::string* pCluster, std::string* pRealId)
{
   // convert any occurrences of - to / since to reverse the construction of the original encoding
   // the - character is used instead of / to make it usable in URLs
   std::string jobIdCopy = jobId;
   boost::replace_all(jobIdCopy, "-", "/");

   // base-64 decode the job ID
   std::vector<unsigned char> decoded;
   core::Error error = core::system::crypto::base64Decode(jobIdCopy, &decoded);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   // construct a string representation of the decoded data
   std::string decodedJobId(decoded.begin(), decoded.end());

   // parse the decoded job ID into its parts
   size_t loc = decodedJobId.find(':');
   if (loc == std::string::npos)
   {
      LOG_ERROR_MESSAGE("Decoded Job ID is invalid: " + decodedJobId);
      return false;
   }

   *pCluster = decodedJobId.substr(0, loc);
   *pRealId = decodedJobId.substr(loc + 1);
   return true;
}

} // namespace util
} // namespace job_launcher
} // namespace rstudio

