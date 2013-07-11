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

#include <monitor/MonitorClient.hpp>

#include <admin/AdminUtils.hpp>
#include <admin/AdminRouter.hpp>
#include <admin/AdminOptions.hpp>

#include "AdminConstants.hpp"

#include "pages/HomePage.hpp"
#include "pages/UsersPage.hpp"
#include "pages/StatsPage.hpp"
#include "pages/LogsPage.hpp"
#include "pages/SessionsPage.hpp"

#define kAdmin          "/admin"
#define kAdminUri       kAdmin "/"
#define kDashboard      kAdminUri "dashboard"
#define kDashboardUri   kDashboard "/"

using namespace core ;

namespace {

// core http server
boost::scoped_ptr<core::http::LocalStreamAsyncServer> s_pHttpServer;

// dictionary of page handlers
std::map<std::string,admin::PageHandlerFunction> s_pageHandlers;

// render page
std::string renderPage(const core::http::Request& request,
                       const std::string& page)
{
   admin::PageHandlerFunction handler = s_pageHandlers[page];
   if (handler)
   {
       std::ostringstream ostr;
       Error error = handler(request, ostr);
       if (error)
       {
          LOG_ERROR(error);
          return std::string();
       }
       else
       {
          return ostr.str();
       }
   }
   else
   {
      return std::string();
   }
}

bool pollProcessSupervisor()
{
   admin::utils::processSupervisor().poll();
   return true;
}

void defaultRequestHandler(const http::Request& request,
                           http::Response* pResponse)
{
   // common redirects for usability
   std::string uri = request.uri();
   if (uri == kAdmin || uri == kAdminUri || uri == kDashboard)
   {
      pResponse->setMovedTemporarily(request, kDashboardUri);
   }
   else if (request.uri() == kDashboardUri)
   {
      // process the main page template and return it
      std::map<std::string,std::string> vars;
      vars["username"] = request.headerValue(kAdminUsernameHeader);
      vars["host"] = request.host();
      vars["home_page"] = renderPage(request, "home");
      vars["sessions_page"] = renderPage(request, "sessions");
      vars["users_page"] = renderPage(request, "users");
      vars["logs_page"] = renderPage(request, "logs");
      vars["stats_page"] = renderPage(request, "stats");
      std::ostringstream pageStream;
      admin::utils::renderTemplate("index.html", vars, pageStream);
      pResponse->setCacheWithRevalidationHeaders();
      pResponse->setCacheableBody(pageStream.str(), request);
   }
   else
   {
      std::string file = http::util::pathAfterPrefix(request, kDashboardUri);
      FilePath wwwPath = admin::options().wwwPath();
      pResponse->setCacheWithRevalidationHeaders();
      pResponse->setCacheableFile(wwwPath.childPath(file), request);
   }
}

} // anonymous namespace


namespace admin {

// add an async handler for the specified prefix within the admin dir
void addHandler(const std::string& prefix,
                const core::http::AsyncUriHandlerFunction& handler)
{
   s_pHttpServer->addHandler(kDashboardUri + prefix, handler);
}

// add a blocking handler for the specified prefix within the admin dir
void addBlockingHandler(const std::string& prefix,
                        const core::http::UriHandlerFunction& handler)
{
   s_pHttpServer->addBlockingHandler(kDashboardUri + prefix, handler);
}


// add a high level page handler (will render it's content inside
// the bootstrap scaffolding for the admin)
void addPageHandler(const std::string& page,
                    const PageHandlerFunction& handler)
{
   s_pageHandlers[page] = handler;
}

void schedulePeriodicWork(const boost::posix_time::time_duration& period,
                          const boost::function<bool()> &execute,
                          bool immediate)
{
   s_pHttpServer->addScheduledCommand(boost::shared_ptr<ScheduledCommand>(
                              new PeriodicCommand(period, execute, immediate)));
}

} // namespace admin


int main(int argc, char * const argv[]) 
{
   try
   { 
      // initialize log
      const char * const kProgramIdentity = "rserver-admin";
      initializeSystemLog(kProgramIdentity, core::system::kLogLevelWarning);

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

      // run scheduled commands frequently since our process supervisor
      // will be tied to the server's scheduler
      boost::posix_time::milliseconds schedulerInterval(50);
      s_pHttpServer->setScheduledCommandInterval(schedulerInterval);

      // register log handler
      monitor::initializeMonitorClient(kMonitorSocketPath,
                                       options.monitorSharedSecret(),
                                       s_pHttpServer->ioService());
      core::system::addLogWriter(monitor::client().createLogWriter(
                                                         kProgramIdentity));

      // register pages
      ExecBlock pageBlock;
      pageBlock.addFunctions()
         (admin::pages::home::initialize)
         (admin::pages::logs::initialize)
         (admin::pages::users::initialize)
         (admin::pages::stats::initialize)
         (admin::pages::sessions::initialize)
      ;
      error = pageBlock.execute();
      if (error)
         return core::system::exitFailure(error, ERROR_LOCATION);

      // add default handler
      s_pHttpServer->addBlockingHandler(kAdmin, defaultRequestHandler);

      // poll the process supervisor periodically
      s_pHttpServer->addScheduledCommand(
         boost::shared_ptr<ScheduledCommand>(new PeriodicCommand(
           schedulerInterval, pollProcessSupervisor, false)));

      // run the server
      error = s_pHttpServer->runSingleThreaded();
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

