#include <core/system/PosixSystem.hpp>

#include <websocketpp/config/asio_client.hpp>
#include "websocketpp/config/debug_asio.hpp"
#include <websocketpp/client.hpp>

using namespace rstudio::core;
using namespace system;

typedef websocketpp::client<websocketpp::config::debug_asio_tls> wsclient;
typedef websocketpp::config::asio_client::message_type::ptr message_ptr;

void onMessage(wsclient* pClient,
               const std::string& stdin,
               websocketpp::connection_hdl hdl, message_ptr msg)
{
    websocketpp::lib::error_code ec;

    std::string input;
    input.push_back('\0'); // indicates we are sending stdin
    input += stdin;
    input.push_back('\n');

    pClient->send(hdl, input, websocketpp::frame::opcode::BINARY, ec);
    if (ec)
    {
       std::cout << "Failed to send stdin: " << ec.message() << std::endl;
    }

    // close the connection - Kubernetes will send an EOF to the process
    // when the connection has been successfully closed
    pClient->close(hdl, websocketpp::close::status::normal, "");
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
   log::setLogLevel(log::LogLevel::INFO);
   log::setProgramId("wsexec");
   initializeStderrLog("wsexec", log::LogLevel::INFO);

   if (argc < 2)
      return exitFailure("No auth token specified", ERROR_LOCATION);
   if (argc < 3)
      return exitFailure("No pod id specified", ERROR_LOCATION);
   if (argc < 4)
      return exitFailure("No stdin specified", ERROR_LOCATION);

   std::string authToken = argv[1];
   std::string podId = argv[2];
   std::string stdin = argv[3];

   std::string url = std::string("https://192.168.99.100:8443/api/v1/namespaces/rstudio/pods/") + podId +
                     "/attach?stdin=true";

   try
   {
      // create websocket client
      wsclient client;
      client.set_access_channels(websocketpp::log::alevel::all);
      client.clear_access_channels(websocketpp::log::alevel::frame_payload);

      client.init_asio();

      client.set_message_handler(websocketpp::lib::bind(
                                    &onMessage, &client, stdin,
                                    websocketpp::lib::placeholders::_1,
                                    websocketpp::lib::placeholders::_2));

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
