/*
 * ServerLoadBalancer.cpp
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

#include "ServerLoadBalancer.hpp"

#include <set>

#include <boost/foreach.hpp>
#include <boost/algorithm/string/trim.hpp>
#include <boost/algorithm/string/join.hpp>

#include <core/Error.hpp>
#include <core/FileSerializer.hpp>
#include <core/SafeConvert.hpp>

#include <core/system/PosixSystem.hpp>

#include <core/json/Json.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/auth/ServerSecureCookie.hpp>

#include <server/ServerSessionManager.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/ServerConstants.hpp>

#include "Common.hpp"
#include "Config.hpp"
#include "NodeStatus.hpp"
#include "CreateSessionProxy.hpp"
#include "ExistingSessionProxy.hpp"

using namespace core;

namespace server {
namespace load_balancer {
  
namespace {

bool proxyFilter(const std::string& username,
                 boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   // leave the request alone if it came from us
   std::string via = ptrConnection->request().headerValue(kViaHeader);
   if (boost::algorithm::contains(via, kViaHeaderValue))
      return false;

   // otherwise we need to proxy it...

   // look for a route hint
   Node route = connectionRoute(ptrConnection);

   // get the list of nodes (with route ordered first)
   std::vector<Node> nodes = config().nodes(route);

   // try to proxy to an existing R session on one of the nodes.
   // if this fails then send another proxy request that will
   // automatically create a session
   ExistingSessionProxy::start(nodes,
                               ptrConnection,
                               boost::bind(CreateSessionProxy::start,
                                           username, _1));

   // true indicates we handled the request
   return true;
}

void filterSessionLaunch(core::r_util::SessionLaunchProfile* pProfile)
{
   // add the --session-route parameter so that sessions can participate
   // in preventing race conditions where a session is simultaneously
   // created on more than one node
   pProfile->config.args.push_back(std::make_pair(
                                           "--session-route",
                                           config().localNode().toString()));
}

} // anonymous namespace


std::string ipRules()
{
   std::ostringstream ostr;
   std::set<std::string> nodes = config().ipAddresses();
   BOOST_FOREACH(const std::string& node, nodes)
   {
      ostr << "allow " << node << ";" << std::endl;
      ostr << "                ";
   }
   return ostr.str();
}

Error initialize()
{
   Error error = config().read();
   if (error)
      return error;

   if (config().isActive())
   {
      // set the proxy filter
      server::session_proxy::setProxyFilter(proxyFilter);

      // add a launch profile filter
      sessionManager().addSessionLaunchProfileFilter(filterSessionLaunch);

      // register a node status endpoint
      server::uri_handlers::addBlocking("/load-balancer/node-status",
                                        handleNodeStatusRequest);
   }

   return Success();
}



} // namespace load_balancer
} // namespace server

