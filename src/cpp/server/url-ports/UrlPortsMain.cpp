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

#include <core/Log.hpp>
#include <core/system/System.hpp>
#include <shared_core/Error.hpp>
#include <server_core/UrlPorts.hpp>

using namespace rstudio;
using namespace rstudio::core;

/**
 * A simple binary that obfuscates a port number
 * 
 * Parameters are provided as command line arguments.
 * @param $1 The token to use to transform the port
 * @param $2 The port number to be transformed
 * 
 * @return The obfuscated port value
 */

int main(int argc, char * const argv[])
{
   try
   {
      // initialize log
      log::setProgramId("rserver-url");
      system::initializeLog("rserver-url", log::LogLevel::WARN);
      if (argc != 3)
      {
         std::cerr << "\nThis binary is not designed for running this way\n"
            "-- the system administrator has been informed\n\n";
         log::logWarningMessage("Innapropriate use of rserver-url", ERROR_LOCATION);
      }
      std::cout << server_core::transformPort(argv[1], std::stoi(argv[2]));
   }
   CATCH_UNEXPECTED_EXCEPTION
   return EXIT_FAILURE;
}
