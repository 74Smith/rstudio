#include <boost/asio/signal_set.hpp>

#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/system/PosixSystem.hpp>

using namespace rstudio::core;
using namespace system;

void onSignal(boost::asio::io_service* pIoService,
              int signal)
{
   LOG_INFO_MESSAGE("Received signal " + safe_convert::numberToString(signal));

   // stop io service to allow process to exit
   pIoService->stop();
}

int main(int argc, char** argv)
{
   log::setLogLevel(log::LogLevel::INFO);
   log::setProgramId("podwatch");
   initializeStderrLog("podwatch", log::LogLevel::INFO);

   if (argc < 2)
      return exitFailure("No auth token specified", ERROR_LOCATION);

   std::string authToken = argv[1];
   boost::asio::io_service ioService;

   boost::shared_ptr<http::TcpIpAsyncClientSsl> pClient =
         boost::make_shared<http::TcpIpAsyncClientSsl>(ioService, "192.168.99.100", "8443", false);

   pClient->request().setMethod("GET");
   pClient->request().setUri("/api/v1/namespaces/rstudio/pods?watch=true");
   pClient->request().setHost("192.168.99.100:8443");
   pClient->request().setHeader("Authorization", "Bearer " + authToken);

   pClient->execute(
    [&](const http::Response& response)
    {
       LOG_ERROR_MESSAGE("Received non-chunk response from server");
       LOG_ERROR_MESSAGE(response.statusMessage() + " - " + response.body());
       ioService.stop();
    },
    [&](const Error& error)
    {
       LOG_ERROR(error);
       ioService.stop();
    },
    [&](const http::Response& response, std::string chunk)
    {
       if (chunk.empty())
       {
          LOG_WARNING_MESSAGE("Server sent final chunk");
          ioService.stop();
          return true;
       }

       std::cout << chunk << std::endl;
       return true;
    });

   // register signal handlers to stop process
   boost::asio::signal_set signalSet(ioService);
   signalSet.add(SIGINT);
   signalSet.add(SIGTERM);
   signalSet.async_wait(boost::bind(&onSignal, &ioService, _2));

   ioService.run();
}
