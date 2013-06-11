/*
 * AdminMain.cpp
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


#include <iostream>
#include <stdio.h>

#include <boost/foreach.hpp>

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/Exec.hpp>
#include <core/ProgramStatus.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/Util.hpp>
#include <core/system/System.hpp>

#include <core/http/LocalStreamAsyncServer.hpp>

#include "AdminConstants.hpp"
#include "AdminOptions.hpp"

#include "pages/DashboardPage.hpp"
#include "pages/LogPage.hpp"

#define kAdmin    "/admin"
#define kAdminUri kAdmin "/"

using namespace core ;

namespace {

void defaultRequestHandler(const http::Request& request,
                           http::Response* pResponse)
{
   // request for one-character short of root location or
   // root location redirects to dashboard
   if (request.uri() == kAdmin || request.uri() == kAdminUri)
   {
      pResponse->setMovedPermanently(request, kAdminUri "dashboard");
      return;
   }

   // cacheable file
   std::string requestedFile = http::util::pathAfterPrefix(request, kAdminUri);
   FilePath wwwPath = admin::options().wwwPath();
   pResponse->setCacheableFile(wwwPath.childPath(requestedFile), request);
}

} // anonymous namespace


int main(int argc, char * const argv[]) 
{
   try
   { 
      // initialize log
      initializeSystemLog("rserver-admin", core::system::kLogLevelWarning);

      // ignore SIGPIPE
      Error error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // read options
      admin::Options& options = admin::options();
      ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode() ;


      // create local stream async server
      http::LocalStreamAsyncServer httpServer("RStudio Admin",
                                              std::string(),
                                              core::system::UserReadWriteMode);
      error = httpServer.init(FilePath(kServerAdminSocketPath));
      if (error)
      {
         LOG_ERROR(error);
         return core::system::exitFailure(error, ERROR_LOCATION);
      }

      // register pages
      ExecBlock pageBlock;
      pageBlock.addFunctions()
         (admin::pages::dashboard::initialize)
         (admin::pages::log::initialize)
      ;
      error = pageBlock.execute();
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      // add default handler
      httpServer.addBlockingHandler(kAdmin, defaultRequestHandler);

      // run the server
      error = httpServer.runSingleThreaded();
      if (error)
      {
         LOG_ERROR(error);
         return core::system::exitFailure(error, ERROR_LOCATION);
      }

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

