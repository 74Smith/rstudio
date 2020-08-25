/*
 * EncryptMain.cpp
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

#include <server_core/http/SecureCookie.hpp>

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

      FilePath secureKeyFile;
      if (argc > 1)
         secureKeyFile = FilePath(argv[1]);

      // read the secure-cookie-key from the passed path
      error = core::http::secure_cookie::initialize(secureKeyFile);
      if (error)
      {
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }

      // when running interactively, prompt for a password
      std::string input;
      if (isatty(fileno(stdin)))
      {
         for (;;)
         {
            char* pass = getpass("Enter the password to be encrypted: ");
            input = pass;
            pass = getpass("Enter the password again: ");
            if (pass == input)
               break;

            printf("The passwords do not match, try it again...\n");
         }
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

      std::string secureKey = core::http::secure_cookie::getKey();
      std::vector<unsigned char> key;
      std::copy(secureKey.begin(), secureKey.end(), std::back_inserter(key));

      // security by obscurity: Transform what's on disk by xor-ing it with some hard-coded stuff.
      // this ensures that if the key leaks only the pairing implementation will be able to decrypt
      std::vector<unsigned char> obscure{223, 99, 111, 160, 122, 212, 223, 105, 37, 190};
      for (std::size_t i = 0; i < key.size(); ++i)
      {
         key[i] ^= obscure[i % obscure.size()];
      }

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
