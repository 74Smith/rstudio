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
#include <boost/thread/mutex.hpp>
#include <boost/thread/recursive_mutex.hpp>
#include <boost/thread/reverse_lock.hpp>
#include <boost/asio.hpp>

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

// the time, in seconds, to wait before shutting down the server due to
// inactivity
#define INACTIVE_SECONDS 180

namespace {

// the root data structure
Filebase base;

// a mutex that guards access to the base--recursive since we may attempt to
// acquire the lock several times from the same connection
boost::recursive_mutex baseMutex;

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

// the current logging level
enum LogLevel
{
   Off,
   Errors,
   Traffic,
   Network,
   All
};
int logLevel = 0;

// the number of active clients, and a timer that shuts us down when we've been
// without active clients for too long
int activeClients = 0;
boost::asio::io_service ioService;
boost::asio::deadline_timer shutdownTimer(ioService);

void onServerTimeout(boost::system::error_code ec)
{
   // this code indicates that the shutdown timer was cancelled because a client
   // connected before it ran down
   if (ec == boost::asio::error::operation_aborted)
      return;

   // we're done here; end the process
   if (logLevel >= Traffic)
      std::cout << "Auto-shutdown: no clients for "
                << INACTIVE_SECONDS << " seconds." << std::endl;

   exit(EXIT_SUCCESS);
}

void emitJson(server* s, websocketpp::connection_hdl hdl,
              core::json::Value json)
{
   // convert the json object to a string
   std::ostringstream ss;
   core::json::write(json, ss);

   // send it over the wire
   websocketpp::lib::error_code ec;
   if (logLevel >= Traffic)
      std::cout << "SEND: " << ss.str() << std::endl;
   s->send(hdl, ss.str(), websocketpp::frame::opcode::text, ec);

   // log the error, if we got one
   if (ec)
   {
      // errors always go to the system log
      LOG_ERROR_MESSAGE(ec.message());

      // log errors to the console if requested
      if (logLevel >= Errors)
         std::cerr << "ERROR: " << ec.message() << std::endl;
   }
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

   // acquire a lock for performing the operation--we don't want two connections
   // to both modify the database at the same time for thread safety reasons
   // (this is overly pessimistic since some operations can be safely
   // interleaved, but safety first!)
   boost::unique_lock<boost::recursive_mutex> opLock(baseMutex) ;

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

void onOpen(server* s, websocketpp::connection_hdl hdl)
{
   activeClients++;
   if (logLevel >= Traffic)
      std::cout << "Client connected; there are now " << activeClients
                << " active client(s)." << std::endl;

   // we have an active client; cancel the inactive timer
   shutdownTimer.cancel();
}

void onClose(server* s, websocketpp::connection_hdl hdl)
{
   // lock the base for modification
   boost::unique_lock<boost::recursive_mutex> closeLock(baseMutex) ;

   activeClients--;
   if (logLevel >= Traffic)
      std::cout << "Client disconnected; there are now " << activeClients
                << " active client(s)." << std::endl;

   // last client disconnected? start a timer and end the process if no new
   // clients connect
   if (activeClients == 0)
   {
      shutdownTimer.expires_from_now(
               boost::posix_time::seconds(INACTIVE_SECONDS));
      shutdownTimer.async_wait(onServerTimeout);
   }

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
   if (logLevel >= Traffic)
      std::cout << "RECV: " << msg->get_payload() << std::endl;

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
   // the main WebSocket server
   server wsServer;

   // the port, whether it was user-specified, and the number of retries for
   // port binding
   long port = 0;
   bool userPort = false;
   unsigned portRetries = 0;

   // provide help, if requested
   if (argc > 1 && strcmp(argv[1], "--help") == 0)
   {
      std::cout <<
         "Usage: filebase [--logLevel N] [port]" << std::endl <<
         "Start a websocket-based server for synchronizing "
            "JSON-based data." << std::endl <<
         std::endl <<
         "Arguments:" << std::endl <<
         " --logLevel N   The level of console logging detail: " << std::endl <<
         "                0 (default) - No console logging" << std::endl <<
         "                1 - Errors only" << std::endl <<
         "                2 - Websocket traffic" << std::endl <<
         "                3 - Network events" << std::endl <<
         "                4 - Everything" << std::endl <<
         " port           The port to listen on" << std::endl <<
         std::endl;
      return EXIT_SUCCESS;
   }

   // validate argument count
   if (argc > 4)
   {
      std::cerr << "Too many arguments." << std::endl;
      return EXIT_FAILURE;
   }

   // extract the specified log level (if any)
   int portArg = 1;
   if (argc > 2 && strcmp(argv[1], "--logLevel") == 0)
   {
      logLevel = strtol(argv[2], NULL, 10);
      if (logLevel == 0)
      {
         std::cerr << "Invalid log level '" << argv[2] << "'." << std::endl;
         return EXIT_FAILURE;
      }
      portArg = 3;
   }

   // initialize seed for random port selection
   srand(time(NULL));

   // extract and validate the port, if specified
   if (portArg < argc)
   {
      port = strtol(argv[portArg], NULL, 10);
      if (port == 0)
      {
         std::cerr << "Unrecognized option '" << argv[portArg] << "'."
                   << std::endl;
         return EXIT_FAILURE;
      }
      if (port <= 1000)
      {
         std::cerr << "Invalid port '" << argv[portArg] << "'." << std::endl;
         return EXIT_FAILURE;
      }
      userPort = true;
   }
   else
   {
      // no user-specified port; pick a random port
      port = 3000 + (rand() % 5000);
   }

   // start the service
   try
   {
      // initialize logging and ASIO
      if (logLevel >= Network)
      {
         wsServer.set_access_channels(websocketpp::log::alevel::all);
         wsServer.clear_access_channels(
                  websocketpp::log::alevel::frame_payload);
      }

      wsServer.init_asio();

      wsServer.set_message_handler(boost::bind(&onMessage, &wsServer, _1, _2));
      wsServer.set_close_handler(boost::bind(&onClose, &wsServer, _1));
      wsServer.set_open_handler(boost::bind(&onOpen, &wsServer, _1));

      // try to bind to the given port
      do
      {
         try
         {
            wsServer.listen(port);
            wsServer.start_accept();
            break;
         }
         catch (websocketpp::exception const& e)
         {
            // rethrow the exception if this isn't the code we're expecting
            // (we're only trying to deal with address in use errors here)
            if (e.code() != websocketpp::transport::asio::error::pass_through)
            {
               throw e;
            }

            // if the user asked us to bind to this port, don't try any other
            // ports, and stop now
            if (userPort)
            {
               std::cerr << "Couldn't bind to port " << port << "."
                         << std::endl;
               return EXIT_FAILURE;
            }

            // try another random port
            port = 3000 + (rand() % 5000);
         }
      }
      while (++portRetries < 20);

      // if we used up all our retries, abort now
      if (portRetries == 20)
      {
         std::cerr << "Couldn't find an available port; invoke with --help "
                      "to see how to specify one." << std::endl;
         return EXIT_FAILURE;
      }

      // shut down the server if no clients connect in time
      shutdownTimer.expires_from_now(
               boost::posix_time::seconds(INACTIVE_SECONDS));
      shutdownTimer.async_wait(onServerTimeout);

      // wait for the shutdown timer on a separate thread, and keep it alive
      // indefinitely (so we can start/stop the timer at any time; otherwise
      // io_service::run() exits when it runs out of async work)
      boost::asio::io_service::work work(ioService);
      boost::thread bt(boost::bind(&boost::asio::io_service::run, &ioService));

      std::cout << "Listening for clients on port " << port << "." << std::endl;

      // run the service (this does not return)
      wsServer.run();
   }
   catch (websocketpp::exception const& e)
   {
      LOG_ERROR_MESSAGE(e.what());
      if (logLevel >= Errors)
         std::cerr << "Aborting Filebase server from WebSocket exception: "
                   << e.what() << std::endl;
   }
   catch (...)
   {
      LOG_ERROR_MESSAGE("Filebase terminated with an unexpected exception");
   }

   return EXIT_SUCCESS;
}

