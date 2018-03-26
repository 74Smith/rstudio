#include <boost/asio/signal_set.hpp>

#include <core/SafeConvert.hpp>
#include <core/system/PosixSystem.hpp>

#include <websocketpp/config/asio_client.hpp>
#include "websocketpp/config/debug_asio.hpp"
#include <websocketpp/client.hpp>

using namespace rstudio::core;
using namespace system;

typedef websocketpp::client<websocketpp::config::debug_asio_tls> wsclient;
typedef websocketpp::config::asio_client::message_type::ptr message_ptr;

websocketpp::connection_hdl* s_hdl;

void onMessage(wsclient* pClient,
               websocketpp::connection_hdl hdl,
               message_ptr msg)
{
   s_hdl = &hdl;

   std::string output = msg->get_payload();
   std::cout << "Received output: " << output << std::endl;
}

void onClose(wsclient* pClient,
             boost::asio::io_service* pIoService,
             websocketpp::connection_hdl hdl)
{
   wsclient::connection_ptr con = pClient->get_con_from_hdl(hdl);
   std::stringstream s;
   std::cout << "close code: " << con->get_remote_close_code() << " ("
             << websocketpp::close::status::get_string(con->get_remote_close_code())
             << "), close reason: " << con->get_remote_close_reason();

   // stop io service to allow process to exit
   pIoService->stop();
}

void onSignal(wsclient* pClient,
              boost::asio::io_service* pIoService,
              int signal)
{
   LOG_INFO_MESSAGE("Received signal " + safe_convert::numberToString(signal));

   // close the connection
   pClient->close(*s_hdl, websocketpp::close::status::normal, "");

   // stop io service to allow process to exit
   pIoService->stop();
}

bool verifyCallback(bool preverified,
                    boost::asio::ssl::verify_context& ctx)
{
   // ignore cert errors
   return true;
}

websocketpp::lib::shared_ptr<boost::asio::ssl::context> tlsInit(websocketpp::connection_hdl hdl)
{

   auto ctx = websocketpp::lib::make_shared<boost::asio::ssl::context>(boost::asio::ssl::context::tlsv12_client);
   ctx->set_verify_callback(&verifyCallback);
   return ctx;
}

int main(int argc, char** argv)
{
   initializeStderrLog("wsexec", kLogLevelInfo);

   if (argc < 2)
      return exitFailure("No auth token specified", ERROR_LOCATION);
   if (argc < 3)
      return exitFailure("No pod id specified", ERROR_LOCATION);

   std::string authToken = argv[1];
   std::string podId = argv[2];

   std::string url = std::string("https://192.168.99.100:8443/api/v1/namespaces/rstudio/pods/") + podId +
                     "/log?follow=true&stdout=true&stderr=true";

   try
   {
      // create websocket client
      wsclient client;
      client.set_access_channels(websocketpp::log::alevel::all);
      client.clear_access_channels(websocketpp::log::alevel::frame_payload);

      boost::asio::io_service ioService;
      client.init_asio(&ioService);

      client.set_message_handler(websocketpp::lib::bind(
                                    &onMessage, &client,
                                    websocketpp::lib::placeholders::_1,
                                    websocketpp::lib::placeholders::_2));

      client.set_close_handler(websocketpp::lib::bind(
                                  &onClose, &client, &ioService,
                                  websocketpp::lib::placeholders::_1));

      client.set_tls_init_handler(&tlsInit);

      websocketpp::lib::error_code ec;
      wsclient::connection_ptr con = client.get_connection(url, ec);
      if (ec)
      {
         std::cout << "could not create connection because: " << ec.message() << std::endl;
         return 0;
      }

      // set kubernetes auth token
      con->append_header("Authorization", "Bearer " + authToken);

      // register signal handlers to stop process
      boost::asio::signal_set signalSet(ioService);
      signalSet.add(SIGINT);
      signalSet.add(SIGHUP);
      signalSet.add(SIGTERM);
      signalSet.async_wait(boost::bind(&onSignal, &client, &ioService, _2));

      // Note that connect here only requests a connection. No network messages are
      // exchanged until the event loop starts running in the next line.
      client.connect(con);

      // Start the ASIO io_service run loop
      // this will cause a single connection to be made to the server
      // exit when this connection is closed.
      client.run();
   }
   catch (websocketpp::exception const & e)
   {
      std::cout << e.what() << std::endl;
   }
}
