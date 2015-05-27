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
#include <websocketpp/frame.hpp>

#include "FilebaseNode.hpp"
#include "Filebase.hpp"

using namespace rstudio;
using namespace rstudio::filebase;
using namespace rstudio::core;

typedef websocketpp::server<websocketpp::config::asio> server;
typedef server::message_ptr message_ptr;

namespace {

Filebase base;

// a set of operations to perform when the connection handle disconnects
std::map<websocketpp::connection_hdl, json::Array> hdlDisconnect;

// a set of known event listeners (path and key) on the given connection handle
// (for cleanup when connection closes)
struct hdlListener {
   EventType type;
   std::string key;
   std::string path;
};
std::map<websocketpp::connection_hdl, std::vector<hdlListener> > hdlListeners;

void emitJson(server* s, websocketpp::connection_hdl hdl,
              core::json::Value json)
{
   std::ostringstream ss;
   core::json::write(json, ss);
   websocketpp::lib::error_code ec;
   std::cerr << "SEND: " << ss.str() << std::endl;
   s->send(hdl, ss.str(), websocketpp::frame::opcode::text, ec);
   // TODO: handle errors here; some are expected if e.g. the connection
   // unexpectedly closes
}

void emitEvent(server* s, websocketpp::connection_hdl hdl,
               const std::string& path, const std::string& type,
               const std::string& key, core::json::Value json)
{
   core::json::Object event;
   event["type"]  = "event";
   event["path"]  = path;
   event["event"] = type;
   event["data"]  = json;
   event["key"]   = key;
   emitJson(s, hdl, event);
}

void emitResult(server* s, websocketpp::connection_hdl hdl,
                int seq, core::json::Value json)
{
   core::json::Object result;
   result["type"] = "result";
   result["seq"]  = seq;
   result["data"] = json;
   emitJson(s, hdl, result);
}

void emitError(server* s, websocketpp::connection_hdl hdl,
               int seq, core::Error error)
{
   core::json::Object err;
   err["type"]    = "error";
   err["seq"]     = seq;
   err["message"] = error.getProperty("message");
   err["code"]    = error.code().value();
   emitJson(s, hdl, err);
}

core::Error performOperation(server* s, websocketpp::connection_hdl hdl,
                             json::Object data, json::Value* result)
{
   std::string op = data["op"].get_str();
   core::Error err = Success();

   if (op == "set")
   {
      std::string path = data["path"].get_str();
      err = base.setValue(path, data["val"]);
      if (result)
         *result = json::Value();
   }
   else if (op == "val")
   {
      std::string path = data["path"].get_str();
      if (result)
         *result = base.get(path);
   }
   else if (op == "remove")
   {
      std::string path = data["path"].get_str();
      err = base.remove(path);
   }
   else if (op == "on" || op == "off")
   {
      std::string path = data["path"].get_str();
      std::string event = data["event"].get_str();
      std::string key = data["key"].get_str();
      std::string startKey = data["start_key"].get_str();
      if (op == "on")
      {
         bool once = data["once"].get_bool();
         err = base.addEventListener(path, startKey, eventType(event),
               boost::make_shared<FilebaseEventListener>(
                  boost::bind(emitEvent, s, hdl, path, event, _1, _2),
                                  key, once));
         // if we added the listener successfully...
         if (!err)
         {
            // check to see if we're tracking listeners for this connection
            // already
            std::map<websocketpp::connection_hdl, std::vector<hdlListener> >
                  ::iterator it = hdlListeners.find(hdl);
            if (it == hdlListeners.end())
            {
               hdlListeners[hdl] = std::vector<hdlListener>();
            }

            // remember this listener so we can clean it up when the connection
            // closes
            hdlListener listener;
            listener.type = eventType(event);
            listener.path = path;
            listener.key = key;
            hdlListeners[hdl].push_back(listener);
         }

      }
      else if (op == "off")
      {
         err = base.removeEventListener(path, eventType(event), key);
      }
   }
   else if (op == "on_disconnect")
   {
      // ensure we have a set of disconnect operations for this connection
      std::map<websocketpp::connection_hdl, json::Array>::iterator it =
            hdlDisconnect.find(hdl);
      if (it == hdlDisconnect.end())
      {
         hdlDisconnect[hdl] = json::Array();
      }

      // add the given operation
      hdlDisconnect[hdl].push_back(data["payload"]);
   }

   return err;
}

void onClose(server* s, websocketpp::connection_hdl hdl)
{
   // when the connection closes, play the queue of operations if we have one
   std::map<websocketpp::connection_hdl, json::Array>::iterator it =
         hdlDisconnect.find(hdl);
   if (it != hdlDisconnect.end())
   {
      for (json::Array::iterator opIt = it->second.begin();
           opIt != it->second.end();
           opIt++)
      {
         performOperation(s, hdl, opIt->get_obj(), NULL);
      }
      hdlDisconnect.erase(it);
   }

   // when the connection closes, remove all event listeners associated with it
   std::map<websocketpp::connection_hdl, std::vector<hdlListener> >::iterator
         lt =  hdlListeners.find(hdl);
   if (lt != hdlListeners.end())
   {
      for (std::vector<hdlListener>::iterator l = lt->second.begin();
           l != lt->second.end();
           l++)
      {
         base.removeEventListener(l->path, l->type, l->key);
      }
      hdlListeners.erase(lt);
   }
}

void onMessage(server* s, websocketpp::connection_hdl hdl, message_ptr msg)
{
   std::cerr << "RECV: " << msg->get_payload() << std::endl;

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

   // perform it!
   core::Error err = performOperation(s, hdl, data, &result);

   // emit a sequenced result if requested
   json::Object::iterator seqIt = data.find("seq");
   if (seqIt != data.end() && seqIt->second.type() == core::json::IntegerType)
   {
      if (err)
      {
         emitError(s, hdl, seqIt->second.get_int(), err);
      }
      else
      {
         emitResult(s, hdl, seqIt->second.get_int(), result);
      }
   }
   else
   {
      emitJson(s, hdl, result);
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
      wsServer.set_close_handler(boost::bind(&onClose, &wsServer, _1));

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

