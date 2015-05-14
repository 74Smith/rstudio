/*
 * FilebaseMain.cpp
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
#include <iostream>
#include <string>
#include <vector>

#include <boost/algorithm/string.hpp>

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/FilePath.hpp>
#include <core/FileSerializer.hpp>
#include <core/system/System.hpp>
#include <core/json/Json.hpp>

#include <websocketpp/config/asio_no_tls.hpp>
#include <websocketpp/server.hpp>

#include "FilebaseNode.hpp"
#include "Filebase.hpp"

using namespace rstudio;
using namespace rstudio::core;

typedef websocketpp::server<websocketpp::config::asio> server;
typedef server::message_ptr message_ptr;

namespace {

Filebase base;

void onMessage(server* s, websocketpp::connection_hdl hdl, message_ptr msg)
{
   // deserialize the message
   json::Value payload;
   json::parse(msg->get_payload(), &payload);

   // we only understand objects
   if (payload.type() != json::ObjectType)
   {
      return;
   }

   // extract the desired operation
   json::Object data = payload.get_obj();
   json::Value result;
   std::string op = data["op"].get_str();

   if (op == "set")
   {
      std::string path = data["path"].get_str();
      base.setValue(path, data["val"].get_str());
      result = base.getValue(path);
   }
   else if (op == "val")
   {
      std::string path = data["path"].get_str();
      result = base.dataSnapshot(path);
   }

   try
   {
      std::ostringstream ss;
      core::json::write(result, ss);
      s->send(hdl, ss.str(), msg->get_opcode());
   }
   catch (const websocketpp::lib::error_code& e)
   {
      LOG_ERROR_MESSAGE(e.message());
   }
}

} // anonymous namespace


int main(int argc, char** argv)
{

   server wsServer;

   try
   {
      // initialize logging and ASIO
      wsServer.set_access_channels(websocketpp::log::alevel::all);
      wsServer.clear_access_channels(
               websocketpp::log::alevel::frame_payload);
      wsServer.init_asio();

      wsServer.set_message_handler(boost::bind(&onMessage, &wsServer, _1, _2));

      // run the service
      wsServer.listen(8788);
      wsServer.start_accept();
      wsServer.run();
   }
   catch (websocketpp::exception const & e)
   {
      std::cout << e.what() << std::endl;
   }
   catch (...)
   {
      std::cout << "other exception" << std::endl;
   }

   return EXIT_SUCCESS;
}
