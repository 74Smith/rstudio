/*
 * Main.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include <sstream>

#include <boost/test/minimal.hpp>

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/system/System.hpp>

#include <core/SecureDictionary.hpp>

using namespace core ;

int test_main(int argc, char * argv[])
{
   try
   { 
      // setup log
      initializeStderrLog("coredev", core::system::kLogLevelWarning);

      // ignore sigpipe
      Error error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);


      secure_dictionary::SecureDictionary dict;
      error = dict.allocate();
      if (error)
      {
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }

      int count = 1000;

      for (int i = 0; i<count; i++)
      {
         std::ostringstream ostr;
         ostr << "string" << i;
         std::string str = ostr.str();

         Error error = dict.set(str, str);
         if (!error)
            error = dict.set(str, str + "B");

         if (error)
         {
            LOG_ERROR(error);
            dict.removeAll();
         }
         else
         {
         }
      }

      for (int i = 0; i<count; i++)
      {
         std::ostringstream ostr;
         ostr << "string" << i;
         std::string str = ostr.str();
         const char * val = dict.get(str);

         if (val != NULL)
            std::cerr << val << std::endl;
         else
            std::cerr << "NULL" << std::endl;

      }

      dict.removeAll();

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

