/*
 * ServerAcls.cpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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

#include <acls/AclsConstants.hpp>

#include "ServerAcls.hpp"

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerSessionManager.hpp>

#include <core/http/LocalStreamAsyncServer.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace acls {

namespace {

void aclRequestHandler(const http::Request& request,
                       http::Response* pResponse)
{
   std::cerr << "ACL got a request on " << request.absoluteUri() << std::endl;
}

void aclMain()
{
   http::LocalStreamAsyncServer aclServer(
            "ACL Management",
            std::string(),
            core::system::EveryoneReadWriteMode);

   // initialize with path to our scoket
   Error error = aclServer.init(FilePath(kAclSocketPath));
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // add handler for setting ACLs
   aclServer.addBlockingHandler(kAclEndpoint, aclRequestHandler);

   // start the server
   error = aclServer.runSingleThreaded();
   if (error)
      LOG_ERROR(error);
}

} // anonymous namespace


Error initialize()
{
   thread::safeLaunchThread(aclMain);
   return Success();
}

} // namespace acls
} // namespace server
} // namespace rstudio
