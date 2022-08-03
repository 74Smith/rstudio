#include <stdlib.h> 
#include "UrlPorts.hpp"
#include <tests/TestThat.hpp>

namespace {


std::string getPortTokenEnvVar()
{
   return "91c63048efb0";
}

} // anonymous namespace
TEST_CASE("Url Ports Main")
{

   SECTION("Provide port")
   {
      int argc = 2;
      char *args[] = {
         (char*)"",
         (char*)"8050",
         NULL
      };
      bool longOutput = false;
      int port;
      std::string portToken;

      char mypath[]="RS_PORT_TOKEN=91c63048efb0"; 
      putenv(mypath);

      bool pass = parseArguments(argc, args, longOutput, &port, &portToken);
      CHECK(pass == true);
      CHECK(longOutput == false);
      CHECK(port == 8050);
      CHECK(portToken == getPortTokenEnvVar());
   }

   SECTION("Provide port, long ouput");
   {
      int argc = 3;
      char *args[] = {
         (char*)"",
         (char*)"-l",
         (char*)"8000",
         NULL
      };
      bool longOutput = false;
      int port;
      std::string portToken;

      char envVars[]="RS_PORT_TOKEN=91c63048efb0"; 
      putenv(envVars);
      bool pass = parseArguments(argc, args, longOutput, &port, &portToken);
      CHECK(pass == true);
      CHECK(longOutput == true);
      CHECK(port == 8000);
      CHECK(portToken == getPortTokenEnvVar());
   }

   SECTION("Provide port and token")
   {
      int argc = 3;
      char *args[] = {
         (char*)"",
         (char*)"8050",
         (char*)"91c63048efb0",
         NULL
      };

      bool longOutput = false;
      int port;
      std::string portToken;

      bool pass = parseArguments(argc, args, longOutput, &port, &portToken);
      CHECK(pass == true);
      CHECK(longOutput == false);
      CHECK(port == 8050);
      CHECK(portToken == getPortTokenEnvVar());
   }

   SECTION("Provide port and token, long output")
   {
      int argc = 4;
      char *args[] = {
         (char*)"",
         (char*)"-l",
         (char*)"8050",
         (char*)"91c63048efb0",
         NULL
      };

      bool longOutput = false;
      int port;
      std::string portToken;

      bool pass = parseArguments(argc, args, longOutput, &port, &portToken);
      CHECK(pass == true);
      CHECK(longOutput == true);
      CHECK(port == 8050);
      CHECK(portToken == getPortTokenEnvVar());
   }
}