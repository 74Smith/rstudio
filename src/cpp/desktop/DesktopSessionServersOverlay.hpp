/*
 * DesktopSessionServersOverlay.hpp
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

#ifndef DESKTOP_SESSION_SERVERS_OVERLAY_HPP
#define DESKTOP_SESSION_SERVERS_OVERLAY_HPP

#include <QObject>

#include <core/FilePath.hpp>
#include <core/activation/LicenseError.hpp>
#include "pro/DesktopLicenseEnginePro.hpp"

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace desktop {

class DesktopSessionServers;
DesktopSessionServers& sessionServers();

class DesktopSessionServers : public QObject
{
   Q_OBJECT
public:
   DesktopSessionServers();

   void showSessionServerOptionsDialog();

Q_SIGNALS:

public:

private:
};

} // namespace desktop
} // namespace rstudio

#endif // DESKTOP_SESSION_SERVERS_OVERLAY_HPP
