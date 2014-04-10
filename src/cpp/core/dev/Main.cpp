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

      SecureDictionary dict;
      error = dict.initialize(256);
      if (error)
         LOG_ERROR(error);

      for (int i = 0; i<100; i++)
      {
         std::ostringstream ostr;
         ostr << "string" << i;
         std::string str = ostr.str();
         dict.set(str, str);
         dict.set(str, str + "B");

         std::cerr << "set " << i << std::endl;
      }

      for (int i = 0; i<100; i++)
      {
         std::ostringstream ostr;
         ostr << "string" << i;
         std::string str = ostr.str();
         std::cerr << dict.get(str) << std::endl;
      }



      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

