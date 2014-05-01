/*
 * NodeStatus.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include "NodeStatus.hpp"

#include <sstream>

#include <core/Error.hpp>
#include <core/SafeConvert.hpp>

#include <core/system/PosixSystem.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/json/Json.hpp>

using namespace core;

namespace server {
namespace load_balancer {

void handleNodeStatusRequest(const http::Request& request,
                             http::Response* pResponse)
{
   // get system info
   core::system::SysInfo sysInfo;
   Error error = core::system::systemInformation(&sysInfo);
   if (error)
   {
      pResponse->setError(error);
      return;
   }

   // get active sessions
   std::vector<PidType> pids;
   error = core::system::pidof("rsession", &pids);
   if (error)
   {
      pResponse->setError(error);
      return;
   }

   // create json for node status
   json::Object nodeStatus;
   nodeStatus["cores"] = safe_convert::numberTo<int>(sysInfo.cores, 1);
   nodeStatus["load1"] = sysInfo.load1;
   nodeStatus["load5"] = sysInfo.load5;
   nodeStatus["load15"] = sysInfo.load15;
   nodeStatus["sessions"] = safe_convert::numberTo<double>(pids.size(), 0);

   // write it
   std::stringstream ostr;
   json::writeFormatted(nodeStatus, ostr);
   pResponse->setContentType("application/json");
   pResponse->setCacheableBody(ostr.str(), request);
}

} // namespace load_balancer
} // namespace server
