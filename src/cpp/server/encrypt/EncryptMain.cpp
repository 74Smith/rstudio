/*
 * EncryptMain.cpp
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
#include <stdio.h>
#include <unistd.h>

#include <core/CrashHandler.hpp>
#include <shared_core/Error.hpp>
#include <shared_core/system/Crypto.hpp>
#include <shared_core/system/encryption/EncryptionConfiguration.hpp>
#include <core/Log.hpp>
#include <core/FileSerializer.hpp>
#include <core/system/System.hpp>
#include <core/system/encryption/Encryption.hpp>

#include <server_core/http/SecureCookie.hpp>
#include <server_core/ServerKeyObfuscation.hpp>

using namespace rstudio;
using namespace rstudio::core;

int main(int argc, char* const argv[]) 
{
   try
   {
      // initialize log
      core::log::setProgramId("rserver-encrypt");
      core::system::initializeLog("rserver-encrypt", core::log::LogLevel::WARN);

      // catch unhandled exceptions
      Error error = core::crash_handler::initialize();
      if (error)
         LOG_ERROR(error);

      FilePath secureKeyFile;
      if (argc > 1)
         secureKeyFile = FilePath(argv[1]);

      // Initialize encryption
      core::system::crypto::encryption::initialize();

      // read the secure-cookie-key from the passed path
      error = core::http::secure_cookie::initialize(secureKeyFile);
      if (error)
      {
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }

      std::string secureKey = core::http::secure_cookie::getKey();
      std::string keyHash = core::http::secure_cookie::getKeyHash();

      // when running interactively, prompt for a password
      std::string password;
      if (isatty(fileno(stdin)))
      {
         printf("Using encryption version: %d\n", core::system::crypto::getMaximumEncryptionVersion());
         printf("Encrypting with key from %s key hash: (%s)\n",
            core::http::secure_cookie::getKeyFileUsed().c_str(),
            keyHash.c_str());
         for (;;)
         {
            char* pass = getpass("Enter the password to be encrypted: ");
            password = pass;
            pass = getpass("Enter the password again: ");
            if (pass == password)
               break;

            printf("The passwords do not match, try it again...\n");
         }
      }
      // when running via script, just reads the input directly
      else
      {
         password = string_utils::consumeStdin(string_utils::StdinSingleLine);
      }

      OBFUSCATE_KEY(secureKey);

      error = core::system::crypto::encryptPassword(secureKey, keyHash, password);
      if (error)
      {
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }
      printf("%s\n", password.c_str());

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE;
}
