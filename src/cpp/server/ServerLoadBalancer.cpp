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

#include <server/ServerUriHandlers.hpp>

#include "ServerSessionManager.hpp"

using namespace core;

namespace server {
namespace load_balancer {
  
namespace {

class Config : boost::noncopyable
{
private:
   // singleton
   Config() {}
   friend Config& config();

public:
   Error read()
   {
      // clear existing data
      localIp_.clear();
      nodes_.clear();

      // check for load balancer config file
      FilePath configFile("/etc/rstudio/load-balancer");
      if (configFile.exists())
      {
         // read file
         std::vector<std::string> lines;
         Error error = core::readStringVectorFromFile(configFile, &lines);
         if (error)
            return error;

         // parse config settings
         std::string section;
         BOOST_FOREACH(const std::string& line, lines)
         {
            if (line == "[nodes]")
            {
               section = "nodes";
               continue;
            }

            if (section == "nodes")
            {
               nodes_.push_back(line);
            }
         }

         // determine the local ip
         std::vector<core::system::IpAddress> addresses;
         error = core::system::ipAddresses(&addresses);
         if (error)
            return error;
         BOOST_FOREACH(const core::system::IpAddress address, addresses)
         {
            std::string addr = address.addr;
            if (std::find(nodes_.begin(), nodes_.end(), addr) !=  nodes_.end())
            {
               localIp_ = addr;
               break;
            }
         }

         // fatal error if we don't have a local ip
         if (localIp_.empty())
         {
            return systemError(
              boost::system::errc::address_not_available,
              "Load balancer configuration error: The local machine's IP "
              "address was not found within the list of available nodes. "
              "Please ensure that the node addresses defined in "
              "/etc/rstudio/load-balancer include one of this machine's "
              "addresses (use the ifconfig utility to enumerate the addresses)",
              ERROR_LOCATION);
         }
      }

      return Success();
   }

   bool isActive() const
   {
      return !localIp().empty();
   }

   std::string localIp() const
   {
      return std::string(localIp_.c_str());
   }

   std::vector<std::string> nodes() const
   {
      return nodes_;
   }

private:
   std::string localIp_;
   std::vector<std::string> nodes_;
};

Config& config()
{
   static Config instance;
   return instance;
}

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

void filterSessionLaunch(core::r_util::SessionLaunchProfile* pProfile)
{
   pProfile->config.args.push_back(std::make_pair("--session-route",
                                                  config().localIp()));
}

} // anonymous namespace


std::string ipRules()
{
   std::ostringstream ostr;
   std::vector<std::string> nodes = config().nodes();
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
      // register a node status endpoint
      server::uri_handlers::addBlocking("/load-balancer/node-status",
                                        handleNodeStatusRequest);

      // add a launch profile filter
      sessionManager().addSessionLaunchProfileFilter(filterSessionLaunch);
   }

   return Success();
}



} // namespace load_balancer
} // namespace server

