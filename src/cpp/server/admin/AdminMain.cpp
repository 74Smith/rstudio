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
#include <core/PeriodicCommand.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/Util.hpp>
#include <core/system/System.hpp>

#include <core/http/LocalStreamAsyncServer.hpp>

#include <admin/AdminUtils.hpp>
#include <admin/AdminRouter.hpp>
#include <admin/AdminOptions.hpp>

#include "AdminConstants.hpp"

#include "pages/DashboardPage.hpp"
#include "pages/LogsPage.hpp"
#include "pages/Reports.hpp"

#define kAdmin    "/admin"
#define kAdminUri kAdmin "/"

using namespace core ;

namespace {

bool pollProcessSupervisor()
{
   admin::utils::processSupervisor().poll();
   return true;
}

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

void pageRequestHandler(const admin::PageHandlerFunction& handler,
                        const http::Request& request,
                        http::Response* pResponse)
{
   // first render the page contents
   std::ostringstream ostr;
   Error error = handler(ostr);
   if (error)
   {
      pResponse->setError(error);
      return;
   }

   // now process the main page template and return it
   std::map<std::string,std::string> vars;
   vars["username"] = request.headerValue(kAdminUsernameHeader);
   vars["host"] = request.host();
   vars["page_content"] = ostr.str();
   std::ostringstream pageStream;
   admin::utils::renderTemplate("page.html", vars, pageStream);
   pResponse->setCacheableBody(pageStream.str(), request);
}

// core http server
boost::scoped_ptr<core::http::LocalStreamAsyncServer> s_pHttpServer;

} // anonymous namespace


namespace admin {

// add an async handler for the specified prefix within the admin dir
void addHandler(const std::string& prefix,
                const core::http::AsyncUriHandlerFunction& handler)
{
   s_pHttpServer->addHandler(kAdminUri + prefix, handler);
}

// add a blocking handler for the specified prefix within the admin dir
void addBlockingHandler(const std::string& prefix,
                        const core::http::UriHandlerFunction& handler)
{
   s_pHttpServer->addBlockingHandler(kAdminUri + prefix, handler);
}


// add a high level page handler (will render it's content inside
// the bootstrap scaffolding for the admin)
typedef boost::function<core::Error(std::ostream&)> PageHandlerFunction;
void addPageHandler(const std::string& page,
                    const PageHandlerFunction& handler)
{
   addBlockingHandler(page, boost::bind(pageRequestHandler, handler, _1, _2));
}

} // namespace admin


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
      s_pHttpServer.reset(new http::LocalStreamAsyncServer(
                                              "RStudio Admin",
                                              std::string(),
                                              core::system::UserReadWriteMode));
      error = s_pHttpServer->init(FilePath(kServerAdminSocketPath));
      if (error)
      {
         LOG_ERROR(error);
         return core::system::exitFailure(error, ERROR_LOCATION);
      }

      // register pages
      ExecBlock pageBlock;
      pageBlock.addFunctions()
         (admin::pages::dashboard::initialize)
         (admin::pages::logs::initialize)
         (admin::pages::reports::initialize)
      ;
      error = pageBlock.execute();
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      // add default handler
      s_pHttpServer->addBlockingHandler(kAdmin, defaultRequestHandler);

      // poll the process supervisor periodically
      s_pHttpServer->addScheduledCommand(
         boost::shared_ptr<ScheduledCommand>(new PeriodicCommand(
            boost::posix_time::seconds(1), pollProcessSupervisor, false)));

      // run the server
      error = s_pHttpServer->run();
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      // wait forever
      s_pHttpServer->waitUntilStopped();

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

