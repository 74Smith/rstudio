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

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <server/ServerUriHandlers.hpp>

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
      clear();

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
      }


      return Success();
   }

   void clear()
   {
      nodes_.clear();
   }

   std::vector<std::string> nodes() const
   {
      return nodes_;
   }

private:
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
   pResponse->setStatusCode(http::status::Ok);
   pResponse->setBodyUnencoded(boost::algorithm::join(config().nodes(), "\n"));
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
   server::uri_handlers::addBlocking("/load-balancer/node-status",
                                     handleNodeStatusRequest);

   return config().read();
}



} // namespace load_balancer
} // namespace server

