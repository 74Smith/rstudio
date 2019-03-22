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

#include <core/CrashHandler.hpp>
#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/FilePath.hpp>
#include <core/FileSerializer.hpp>
#include <core/FileLock.hpp>
#include <core/system/System.hpp>
#include <core/system/FileMode.hpp>
#include <core/json/Json.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>
#include <core/Thread.hpp>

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

// the root data structure
Filebase s_base;

// a mutex that guards access to the base--recursive since we may attempt to
// acquire the lock several times from the same connection
boost::recursive_mutex s_baseMutex;

// a set of operations to perform when the connection handle disconnects
std::map<websocketpp::connection_hdl, json::Array> hdlDisconnect;

// a set of known event listeners (path and key) on the given connection handle
// (for cleanup when connection closes)
struct hdlListener {
   EventType type;
   std::string key;
   std::string path;
};
std::map<websocketpp::connection_hdl, std::vector<hdlListener> > s_hdlListeners;

// the current logging level
enum LogLevel
{
   Off,
   Errors,
   Traffic,
   Network,
   All
};
int s_logLevel = 0;

// number of seconds to wait before shutting down
int s_joinSeconds = 180;
int s_leaveSeconds = 10;

// the number of active clients, and a timer that shuts us down when we've been
// without active clients for too long
int s_activeClients = 0;
boost::asio::io_service s_ioService;
boost::asio::deadline_timer s_shutdownTimer(s_ioService);

void onServerTimeout(boost::system::error_code ec)
{
   // this code indicates that the shutdown timer was cancelled because a client
   // connected before it ran down
   if (ec == boost::asio::error::operation_aborted)
      return;

   // we're done here; end the process
   if (s_logLevel >= Traffic)
      std::cout << "Auto-shutdown: no clients, timed out." << std::endl;

   // clean up any locks
   FileLock::cleanUp();
   
   // success
   ::exit(EXIT_SUCCESS);
}

void emitJson(server* s, websocketpp::connection_hdl hdl,
              core::json::Value json)
{
   // convert the json object to a string
   std::ostringstream ss;
   core::json::write(json, ss);

   // make sure this handle still refers to a connection before we try to
   // send data over it
   websocketpp::lib::error_code ec;
   s->get_con_from_hdl(hdl, ec);
   if (ec.value() > 0)
      return;

   // send it over the wire
   if (s_logLevel >= Traffic)
      std::cout << "SEND: " << ss.str() << std::endl;
   s->send(hdl, ss.str(), websocketpp::frame::opcode::text, ec);

   // log the error, if we got one
   if (ec)
   {
      // errors always go to the system log
      LOG_ERROR_MESSAGE(ec.message());

      // log errors to the console if requested
      if (s_logLevel >= Errors)
         std::cerr << "ERROR: " << ec.message() << std::endl;
   }
}


void emitEvent(server* s, websocketpp::connection_hdl hdl,
               const std::string& path, const std::string& type,
               const std::string& listenKey, const std::string& key,  
               core::json::Value json)
{
   core::json::Object event;
   event["type"]       = "event";
   event["path"]       = path;
   event["event"]      = type;
   event["data"]       = json;
   event["key"]        = key;
   event["listen_key"] = listenKey;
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
   RECURSIVE_LOCK_MUTEX(s_baseMutex)
   {
      if (op == "set")
      {
         std::string path = data["path"].get_str();
         err = s_base.setValue(path, data["val"]);
         if (result)
            *result = json::Value();
      }
      else if (op == "val")
      {
         std::string path = data["path"].get_str();
         if (result)
            *result = s_base.get(path);
      }
      else if (op == "remove")
      {
         std::string path = data["path"].get_str();
         err = s_base.remove(path);
      }
      else if (op == "on" || op == "off")
      {
         std::string path = data["path"].get_str();
         std::string event = data["event"].get_str();
         std::string key = data["key"].get_str();
         if (op == "on")
         {
            std::string startKey = data["start_key"].get_str();
            bool once = data["once"].get_bool();
            bool newValues = data["new_values"].get_bool();
            err = s_base.addEventListener(path, 
                  newValues,
                  boost::make_shared<FilebaseEventListener>(
                     boost::bind(emitEvent, s, hdl, path, event, key, _1, _2),
                                     key, startKey, eventType(event), once));
            // if we added the listener successfully...
            if (!err)
            {
               // check to see if we're tracking listeners for this connection
               // already
               std::map<websocketpp::connection_hdl, std::vector<hdlListener> >
                     ::iterator it = s_hdlListeners.find(hdl);
               if (it == s_hdlListeners.end())
               {
                  s_hdlListeners[hdl] = std::vector<hdlListener>();
               }

               // remember this listener so we can clean it up when the connection
               // closes
               hdlListener listener;
               listener.type = eventType(event);
               listener.path = path;
               listener.key = key;
               s_hdlListeners[hdl].push_back(listener);
            }

         }
         else if (op == "off")
         {
            err = s_base.removeEventListener(path, key);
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
      else if (op == "cancel_disconnect") 
      {
         std::string path = data["path"].get_str();
         std::map<websocketpp::connection_hdl, json::Array>::iterator it =
               hdlDisconnect.find(hdl);
         if (it != hdlDisconnect.end())
         {
            // allocate new array of operations
            json::Array newOps;

            // insert all those operations which have a path not beginning
            // with the path given
            for (json::Array::iterator opIt = it->second.begin();
                 opIt != it->second.end(); 
                 opIt++)
            {
               if ((*opIt).type() == json::ObjectType)
               {
                  std::string opPath;
                  Error objError = json::readObject((*opIt).get_obj(),
                        "path", &opPath);
                  if (!objError && opPath.length() >= path.length() &&
                      opPath.substr(0, path.length()) == path)
                  {
                     // this op has a path and it's beneath the one specified;
                     // skip it
                     continue;
                  }
               }
               newOps.push_back(*opIt);
            }

            // replace array of operations
            hdlDisconnect[hdl] = newOps;
         }
      }
   }
   END_LOCK_MUTEX

   return err;
}

void onOpen(server* s, websocketpp::connection_hdl hdl)
{
   s_activeClients++;
   if (s_logLevel >= Traffic)
      std::cout << "Client connected; there are now " << s_activeClients
                << " active client(s)." << std::endl;

   // we have an active client; cancel the inactive timer
   s_shutdownTimer.cancel();
}

void onClose(server* s, websocketpp::connection_hdl hdl)
{
   // lock the base for modification
   RECURSIVE_LOCK_MUTEX(s_baseMutex)
   {
      s_activeClients--;
      if (s_logLevel >= Traffic)
         std::cout << "Client disconnected; there are now " << s_activeClients
                   << " active client(s)." << std::endl;

      // did everyone leave (or is there only one person left)? start a timer
      // and end the process if no new clients connect
      if (s_activeClients < 2)
      {
         // if there's just one person left, wait a few seconds before ending
         // the session; if everyone's gone, end right away
         // (this gives a second user time to rejoin if e.g. they briefly close
         // and reopen the session)
         int expireSeconds = s_leaveSeconds;
         if (s_activeClients == 0)
            s_leaveSeconds = 1;

         s_shutdownTimer.expires_from_now(
                  boost::posix_time::seconds(expireSeconds));
         s_shutdownTimer.async_wait(onServerTimeout);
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
            performOperation(s, hdl, (*opIt).get_obj(), NULL);
         }
         hdlDisconnect.erase(it);
      }

      // when the connection closes, remove all event listeners associated with
      // it
      std::map<websocketpp::connection_hdl, std::vector<hdlListener> >::iterator
            lt =  s_hdlListeners.find(hdl);
      if (lt != s_hdlListeners.end())
      {
         for (std::vector<hdlListener>::iterator l = lt->second.begin();
              l != lt->second.end();
              l++)
         {
            s_base.removeEventListener(l->path, l->key);
         }
         s_hdlListeners.erase(lt);
      }
   }
   END_LOCK_MUTEX
}

void onHttp(server* s, websocketpp::connection_hdl hdl) {
    server::connection_ptr con = s->get_con_from_hdl(hdl);

    std::stringstream output;
    json::Value data = s_base.get("");
    output << "<html><body><pre>" << std::endl;
    json::writeFormatted(data, output);
    output << "</pre></body><html>" << std::endl;

    con->set_status(websocketpp::http::status_code::ok);
    con->set_body(output.str());
}

void onMessage(server* s, websocketpp::connection_hdl hdl, message_ptr msg)
{
   if (s_logLevel >= Traffic)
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
   if (seqIt != data.end() && (*seqIt).value().type() == core::json::IntegerType)
   {
      if (err)
      {
         emitError(s, hdl, (*seqIt).value().get_int(), err);
      }
      else
      {
         emitResult(s, hdl, (*seqIt).value().get_int(), result);
      }
   }
   else
   {
      emitJson(s, hdl, result);
   }
}

// simple class for writing and automatically cleaning up a sentry file when the
// program exits
class SentryFile {
public:
   
   SentryFile()
      : pFileLock_(FileLock::createDefault()),
        fileLock_(*pFileLock_)
   {
   }

   // write a sentry file (and remember its location for cleanup later)
   void write(const std::string& filePath, const std::string& url,
              int port)
   {
      sentryPath_ = FilePath(filePath);
      core::Error error =
            core::writeStringToFile(
               sentryPath_,
               boost::lexical_cast<std::string>(
                  core::system::currentProcessId()) + "," +
               url + boost::lexical_cast<std::string>(port));
      // log an error if we couldn't write the sentry
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      // acquire an advisory lock on the file to let the server know we're alive
      FilePath lockFilePath =
            sentryPath_.parent().complete(sentryPath_.stem() + ".lock");
      error = fileLock_.acquire(lockFilePath);
      if (error)
         LOG_ERROR(error);
      error = core::system::changeFileMode(lockFilePath,
                                        core::system::EveryoneReadWriteMode);
      if (error)
         LOG_ERROR(error);
   }

   ~SentryFile()
   {
     try
     {
         Error error = fileLock_.release();
         if (error)
            LOG_ERROR(error);
         error = sentryPath_.removeIfExists();
         if (error)
            LOG_ERROR(error);
      }
      catch(...)
      {
         // ignore errors during cleanup
      }
   }
private:
   FilePath sentryPath_;
   boost::shared_ptr<FileLock> pFileLock_;
   FileLock& fileLock_;
};

// delay sentry file construction so we can control file lock initialization
SentryFile& sentryFile()
{
   static SentryFile instance;
   return instance;
}

} // anonymous namespace

int main(int argc, char** argv)
{
   // catch unhandled exceptions
   Error error = core::crash_handler::initialize();
   if (error)
      LOG_ERROR(error);

   // the main WebSocket server
   server wsServer;

   // the port, whether it was user-specified, and the number of retries for
   // port binding
   long port = 0;
   bool userPort = false;
   unsigned portRetries = 0;

   // the sentry file (to clean up on exit)
   std::string sentryFilePath;
   std::string sentryUrl;

   // initial data for the filebase
   std::string initialDataPath;

   boost::program_options::options_description filebase("filebase");
   filebase.add_options()
      ("port",
         boost::program_options::value<long>(&port)->default_value(0),
         "port to listen on (0 for pick random)")
      ("log-level",
         boost::program_options::value<int>(&s_logLevel)->default_value(1),
         "level of console logging detail:\n"
         "  0 - no console logging\n"
         "  1 - errors only\n"
         "  2 - websocket traffic\n"
         "  3 - network events\n"
         "  4 - everything")
      ("sentry-file",
          boost::program_options::value<std::string>(&sentryFilePath)
            ->default_value(""),
          "sentry file (removed on exit)")
      ("sentry-url",
          boost::program_options::value<std::string>(&sentryUrl)
            ->default_value(""),
          "URL to write to sentry file (less port)")
      ("join-timeout",
          boost::program_options::value<int>(&s_joinSeconds)
            ->default_value(180),
          "seconds to wait for first user to join")
      ("leave-timeout",
          boost::program_options::value<int>(&s_leaveSeconds)
            ->default_value(10),
          "seconds to wait to terminate after only one user remains")
      ("initial-data",
          boost::program_options::value<std::string>(&initialDataPath)
            ->default_value(""),
          "populate initial data from a JSON file");

   program_options::OptionsDescription optionsDesc("filebase");
   optionsDesc.commandLine.add(filebase);

   // collect and validate options
   ProgramStatus status = core::program_options::read(optionsDesc, argc, argv);
   if (status.exit())
      return status.exitCode();

   // initialize seed for random port selection
   srand(time(NULL));

   if (port == 0)
   {
      // no user-specified port; pick a random port
      port = 3000 + (rand() % 5000);
   }
   else
   {
      // user-specified port
      userPort = true;
   }

   // if the user specified a JSON file, read it directly into the filebase
   if (!initialDataPath.empty())
   {
      std::string initialContents;
      json::Value initialData;

      // read and parse the data (and fail hard if we can't)
      core::Error err = core::readStringFromFile(FilePath(initialDataPath),
                                                 &initialContents);
      if (err)
      {
         LOG_ERROR(err);
         return EXIT_FAILURE;
      }
      if (core::json::parse(initialContents, &initialData))
      {
         s_base.setValue("/", initialData);
      }
      else
      {
         std::string errMessage = "Failed to parse JSON in " + initialDataPath;

         // we want this one to show up in server logs as well as the console
         LOG_ERROR_MESSAGE(errMessage);
         std::cerr << errMessage << std::endl;

         return EXIT_FAILURE;
      }
   }

   // start the service
   try
   {
      // initialize logging and ASIO
      if (s_logLevel >= Network)
      {
         wsServer.set_access_channels(websocketpp::log::alevel::all);
         wsServer.clear_access_channels(
                  websocketpp::log::alevel::frame_payload);
      }
      else
      {
         wsServer.set_access_channels(websocketpp::log::alevel::none);
      }

      wsServer.init_asio();

      wsServer.set_message_handler(boost::bind(&onMessage, &wsServer, _1, _2));
      wsServer.set_http_handler(boost::bind(&onHttp, &wsServer, _1));
      wsServer.set_close_handler(boost::bind(&onClose, &wsServer, _1));
      wsServer.set_open_handler(boost::bind(&onOpen, &wsServer, _1));


      // try to bind to the given port
      do
      {
         try
         {
            if (FilePath("/proc/net/if_inet6").exists())
            {
               // listen will fail without ipv6 support on the machine so we
               // only use it for machines with a ipv6 stack
               wsServer.listen(port);
            }
            else
            {
               // no ipv6 support, fall back to ipv4
               wsServer.listen(boost::asio::ip::tcp::v4(), port);
            }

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
      s_shutdownTimer.expires_from_now(
               boost::posix_time::seconds(s_joinSeconds));
      s_shutdownTimer.async_wait(onServerTimeout);
      
      // initialize file locks
      FileLock::initialize();
      FileLock::refreshPeriodically(s_ioService);

      // wait for the shutdown timer on a separate thread, and keep it alive
      // indefinitely (so we can start/stop the timer at any time; otherwise
      // io_service::run() exits when it runs out of async work)
      boost::asio::io_service::work work(s_ioService);
      boost::thread bt(boost::bind(&boost::asio::io_service::run, &s_ioService));

      std::cout << "Listening for clients on port " << port << "." << std::endl;

      // save sentry file if requested
      if (!sentryFilePath.empty())
      {
         sentryFile().write(sentryFilePath, sentryUrl, port);
      }

      // run the service (this does not return)
      wsServer.run();
   }
   catch (websocketpp::exception const& e)
   {
      LOG_ERROR_MESSAGE(e.what());
      if (s_logLevel >= Errors)
         std::cerr << "Aborting Filebase server from WebSocket exception: "
                   << e.what() << std::endl;
   }
   catch (...)
   {
      LOG_ERROR_MESSAGE("Filebase terminated with an unexpected exception");
   }

   return EXIT_SUCCESS;
}

