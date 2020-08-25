/*
 * AclsMain.cpp
 *
 * Copyright (C) 2020 by RStudio, PBC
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
#include <stdio.h>
#include <unistd.h>

#include <core/CrashHandler.hpp>
#include <shared_core/Error.hpp>
#include <shared_core/system/Crypto.hpp>
#include <core/Log.hpp>
#include <core/FileSerializer.hpp>
#include <core/system/System.hpp>

using namespace rstudio;
using namespace rstudio::core;

int main(int argc, char* const argv[]) 
{
   try
   {
      // initialize log
      core::log::setProgramId("rserver-encrypt");
      core::system::initializeSystemLog("rserver-encrypt", core::log::LogLevel::WARN);

      // catch unhandled exceptions
      Error error = core::crash_handler::initialize();
      if (error)
         LOG_ERROR(error);

      if (argc < 2)
      {
         LOG_ERROR_MESSAGE("Secure key file path missing");
         return EXIT_FAILURE;
      }

      // read the secure-cookie-key from the passed path
      std::string secureKey;
      error = core::readStringFromFile(FilePath(argv[1]), &secureKey);
      if (error)
      {
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }

      // when running interactively, prompt for a password
      std::string input;
      if (isatty(fileno(stdin)))
      {
         char* pass = getpass("Enter the password to be encrypted: ");
         input = pass;
      }
      // when running via script, just reads the input directly
      else
      {
         char ch;
         while((ch = ::fgetc(stdin)) != EOF)
         {
            if (ch == '\n')
               break;
            input.push_back(ch);
         }
      }

      std::vector<unsigned char> key;
      std::copy(secureKey.begin(), secureKey.end(), std::back_inserter(key));

      std::vector<unsigned char> data;
      std::copy(input.begin(), input.end(), std::back_inserter(data));

      // generate iv and encrypt the input
      std::vector<unsigned char> iv;
      error = core::system::crypto::random(32, iv);
      if (error)
      {
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }
      std::vector<unsigned char> encrypted;
      error = core::system::crypto::aesEncrypt(data, key, iv, encrypted);
      if (error)
      {
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }

      // binary result is 32 bytes of iv + encrypted data
      std::vector<unsigned char> result;
      std::copy(iv.begin(), iv.end(), std::back_inserter(result));
      std::copy(encrypted.begin(), encrypted.end(), std::back_inserter(result));

      // encode and print output
      std::string output;
      error = core::system::crypto::base64Encode(result.data(), result.size(), output);
      if (error)
      {
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }
      printf("%s\n", output.c_str());

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE;
}
