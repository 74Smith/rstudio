/*
 * AclsMain.cpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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

#include <sys/capability.h>

#include <core/Error.hpp>
#include <core/Log.hpp>

using namespace rstudio;
using namespace rstudio::core;

Error dropCaps()
{
   cap_value_t needed[] = { CAP_FOWNER };
   cap_t caps;

   // get and then clear the initial set of capabilities
   caps = cap_get_proc();
   if (caps == NULL) 
      return systemError(errno, ERROR_LOCATION);
   if (::cap_clear(caps))
      return systemError(errno, ERROR_LOCATION);

   // set up the capability we need
   if (::cap_set_flag(caps, CAP_EFFECTIVE, 1, needed, CAP_SET))
      return systemError(errno, ERROR_LOCATION);
   if (::cap_set_flag(caps, CAP_PERMITTED, 1, needed, CAP_SET))
      return systemError(errno, ERROR_LOCATION);

   // apply the new set of capabilities
   if (::cap_set_proc(caps))
      return systemError(errno, ERROR_LOCATION);

   return Success();
}

int main(int argc, char * const argv[]) 
{
   try
   { 
      LOG_ERROR_MESSAGE("ACL binary invoked.");
      
      // drop unneeded capabilities 
      Error error = dropCaps();
      if (error) 
      {
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE;
}
