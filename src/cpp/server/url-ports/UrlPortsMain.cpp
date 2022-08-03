/*
 * UrlPortsMain.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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
#include <cstdlib>

#include <core/Log.hpp>
#include <core/system/System.hpp>
#include <shared_core/Error.hpp>
#include <server_core/UrlPorts.hpp>

using namespace rstudio;
using namespace rstudio::core;

/**
 * This executable is used by programs such as quarto, that need to launch a server on behalf of a given session user. This program takes the port number and a secure token and returns an obfuscated URL that rserver will accept in order to proxy traffic to the specific port for the session user.  
 * 
 * Parameters are provided as command line arguments.
 * @param $1 The port number to be transformed
 * @param $2 (optional) The token to use to transform the port. If no port is provided,
 * the token will be read from RS_PORT_TOKEN
 * 
 * @return The obfuscated port value
 */

void printExitError()
{
   std::cerr << "\nrserver-url: invalid options\n\n"
      "Usage: rserver-url -<OPTIONAL FLAGS> <PORT> <TOKEN>\n"
      "TOKEN is optional when the environment variable RS_PORT_TOKEN is set.\n\n" 
      "Optional flags:\n"
      "   l: long - displays the complete URL.\n\n";
}

int main(int argc, char * const argv[])
{
   if (argc < 2)
   {
      printExitError();
      return EXIT_FAILURE;
   }

   bool longOutput = false;
   int port;
   std::string portToken = std::getenv("RS_PORT_TOKEN");

   if (std::string(argv[1]).at(0) == '-')
   {
      if (std::string(argv[1]).at(1) != 'l')
      {
         printExitError();
         return EXIT_FAILURE;
      }

      longOutput = true;
      if (argc < 3 || argc > 4 || (argc == 3 && portToken.empty()))
      {
         printExitError();
         return EXIT_FAILURE;
      }
      if (argc != 3)
      {
         portToken = argv[3];
      }
      try
      {
         port = std::stoi(argv[2]);
      }
      CATCH_UNEXPECTED_EXCEPTION
   }
   else
   {
      if (argc > 3 || (argc == 2 && portToken.empty()))
      {
         printExitError();
         return EXIT_FAILURE;
      }
      if (argc > 2)
      {
         portToken = argv[2];
      }
      try
      {
         port = std::stoi(argv[1]);
      }
      CATCH_UNEXPECTED_EXCEPTION
   }

   if (!longOutput)
   {
      std::cout << server_core::transformPort(portToken, port);
      return EXIT_SUCCESS;
   }
   else
   {
      std::string url = std::string(std::getenv("RS_SERVER_URL")) + std::string(std::getenv("RS_SESSION_URL")) + "p/";
      url += server_core::transformPort(portToken, port) + "/";
      std::cout << url << std::endl;
      return EXIT_SUCCESS;
   }
   return EXIT_FAILURE;
}
