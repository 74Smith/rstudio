/*
 * RemoteDesktopSessionLauncher.cpp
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

#include "RemoteDesktopSessionLauncher.hpp"

#include <core/http/URL.hpp>

#include "DesktopOptions.hpp"
#include "DesktopActivationOverlay.hpp"

#define RUN_DIAGNOSTICS_LOG(message) if (desktop::options().runDiagnostics()) \
             std::cout << (message) << std::endl;

using namespace rstudio::core;

namespace rstudio {
namespace desktop {

void RemoteDesktopSessionLauncher::launchFirstSession()
{
   // build a new new launch context
   QString host, port;
   QUrl url;
   buildLaunchContext(&host, &port, &url);

   pMainWindow_ = new MainWindow(url, true);
   pMainWindow_->setAttribute(Qt::WA_DeleteOnClose);
   pAppLaunch_->setActivationWindow(pMainWindow_);

   desktop::options().restoreMainWindowBounds(pMainWindow_);

   RUN_DIAGNOSTICS_LOG("\nConnected to R session, attempting to initialize...\n");

   // show the window (but don't if we are doing a --run-diagnostics)
   if (!options().runDiagnostics())
   {
      finalPlatformInitialize(pMainWindow_);
      pMainWindow_->show();
      desktop::activation().setMainWindow(pMainWindow_);
      pAppLaunch_->activateWindow();
      pMainWindow_->loadUrl(url);
   }

   qApp->setQuitOnLastWindowClosed(true);
}

void RemoteDesktopSessionLauncher::closeAllSatellites()
{
   QWidgetList topLevels = QApplication::topLevelWidgets();
   for (auto pWindow : topLevels)
   {
      if (pWindow != pMainWindow_)
        pWindow->close();
   }
}

void RemoteDesktopSessionLauncher::buildLaunchContext(QString* pHost,
                                                      QString* pPort,
                                                      QUrl* pUrl) const
{
   http::URL url(server_.getUrl());
   *pHost = QString::fromStdString(url.hostname());
   *pPort = QString::fromStdString(url.portStr());
   *pUrl = QUrl(QString::fromUtf8("http://") + *pHost +
                QString::fromUtf8(":") + *pPort + QString::fromUtf8("/s/d5de8cfc78a3105f30857/"));
}


} // namespace desktop
} // namespace rstudio
