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

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/ProgramStatus.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/Util.hpp>
#include <core/system/System.hpp>

#include <core/http/LocalStreamAsyncServer.hpp>

#include "AdminConstants.hpp"
#include "AdminOptions.hpp"

#define kAdminUri "/admin/"

using namespace core ;

namespace {


void handlePaneRequest(const http::Request& request,
                       http::Response* pResponse)
{
   //std::string requestedPane = http::util::pathAfterPrefix(request, prefix);

   FilePath indexPath = admin::options().wwwPath().complete("index.html");
   pResponse->setCacheableFile(indexPath, request);
}

void handleCacheableFileRequest(const std::string& prefix,
                                const core::FilePath& srcPath,
                                const http::Request& request,
                                http::Response* pResponse)
{
   std::string requestedFile = http::util::pathAfterPrefix(request, prefix);
   pResponse->setCacheableFile(srcPath.childPath(requestedFile), request);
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

      httpServer.addBlockingHandler(kAdminUri "dashboard",
                                    handlePaneRequest);

      // add default handler for static files
      httpServer.addBlockingHandler(
               kAdminUri,
               boost::bind(handleCacheableFileRequest,
                           kAdminUri,
                           options.wwwPath(),
                           _1, _2));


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

