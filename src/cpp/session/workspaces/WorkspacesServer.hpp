/*
 * WorkspacesServer.hpp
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

#ifndef SESSION_WORKSPACES_SERVER_HPP
#define SESSION_WORKSPACES_SERVER_HPP

#include <boost/utility.hpp>

#include <boost/asio/signal_set.hpp>

#include <core/http/AsyncConnection.hpp>
#include <core/http/LocalStreamAsyncServer.hpp>

namespace rstudio {

namespace core {
   class Error;
}

namespace session {
namespace workspaces {

core::Error renderTemplate(const std::string& templateName,
                           const std::map<std::string, std::string> &vars,
                           std::ostream& os);

void showErrorPage(const core::Error& error,
                   const core::http::Request& request,
                   core::http::Response& response);

// singleton
class Server;
Server& server();

// server
class Server : boost::noncopyable
{
private:
   Server();
   friend Server& server();
public:
   virtual ~Server() {}

   core::Error init();

   void addScheduledCommand(boost::shared_ptr<core::ScheduledCommand> pCmd);

   core::Error run(
       boost::function<void()> onBeforeStop = boost::function<void()>());

   boost::asio::io_service& ioService() { return httpServer_.ioService(); }

private:

   void stopServer();
   void addTerminationSignal(int sig);
   void handleTerminationSignal(const boost::system::error_code& ec);

   bool checkForTimeout();
   void recordLastRequestTime();
   boost::posix_time::ptime now();

private:
   core::http::LocalStreamAsyncServer httpServer_;
   boost::asio::signal_set terminationSignalSet_;
   boost::posix_time::ptime lastRequestTime_;
   boost::function<void()> onBeforeStop_;
};


} // namespace workspaces
} // namespace session
} // namespace rstudio

#endif // SESSION_WORKSPACES_SERVER_HPP

