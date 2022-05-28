/*
 * LauncherServer.hpp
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

#ifndef SESSION_LAUNCHER_SERVER_HPP
#define SESSION_LAUNCHER_SERVER_HPP

#include <boost/utility.hpp>

#include <boost/asio/signal_set.hpp>

#include <core/r_util/RSessionLaunchProfile.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/http/LocalStreamAsyncServer.hpp>

namespace rstudio {

namespace core {
   class Error;
}

namespace launcher {

class Server : boost::noncopyable
{
public:
   Server(boost::function<core::Error(boost::shared_ptr<core::r_util::SessionLaunchProfile>&)> onLaunch,
          boost::function<void()> onSIGCHILD);
   core::Error init();
   core::Error run();
   boost::asio::io_service& ioService();

private:
   void waitForSigChild();
   void handleSigChild(const boost::system::error_code& error);
   void handleSessionLaunch(
               UidType serverUserUid,
               boost::shared_ptr<core::http::AsyncConnection> ptrConnection);

   core::http::LocalStreamAsyncServer httpServer_;
   boost::asio::signal_set signalSet_;
   boost::function<core::Error(boost::shared_ptr<core::r_util::SessionLaunchProfile>&)> onLaunch_;
   boost::function<void()> onSIGCHILD_;
};


} // namespace launcher
} // namespace rstudio

#endif // SESSION_LAUNCHER_SERVER_HPP

