/*
 * RemoteDesktopSessionLauncher.hpp
 *
 * Copyright (C) 2019 by RStudio, Inc.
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

#ifndef REMOTE_DESKTOP_SESSION_LAUNCHER_HPP
#define REMOTE_DESKTOP_SESSION_LAUNCHER_HPP

#include <string>

#include <boost/utility.hpp>

#include <core/Error.hpp>
#include <core/FilePath.hpp>

#include "DesktopApplicationLaunch.hpp"
#include "DesktopMainWindow.hpp"

#include "DesktopSessionServersOverlay.hpp"

namespace rstudio {
namespace desktop {

class RemoteDesktopSessionLauncher : public QObject
{
   Q_OBJECT
public:
   RemoteDesktopSessionLauncher(const SessionServer& server,
                                ApplicationLaunch* pAppLaunch)
      : server_(server),
        pAppLaunch_(pAppLaunch),
        pMainWindow_(nullptr)
   {
   }

   void launchFirstSession();

public Q_SLOTS:
   void onCookieAdded(const QNetworkCookie& cookie);

private:
   void closeAllSatellites();

   std::string getWorkspacesUrl();
   core::Error getSessionId(std::string* pSessionId);
   void buildLaunchContext(const std::string& sessionId,
                           QString* pHost,
                           QString* pPort,
                           QUrl* pUrl) const;


private:
   SessionServer server_;
   ApplicationLaunch* pAppLaunch_;
   MainWindow* pMainWindow_;

   std::vector<QNetworkCookie> authCookies_;
};

} // namespace desktop
} // namespace rstudio

#endif // REMOTE_DESKTOP_SESSION_LAUNCHER_HPP
