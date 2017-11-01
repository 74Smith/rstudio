/*
 * DesktopRemoteLicensePro.hpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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

#ifndef DESKTOP_REMOTE_LICENSE_PRO_HPP
#define DESKTOP_REMOTE_LICENSE_PRO_HPP

#include <QObject>
#include <QProcess>
#include <QTimer>

#include <core/system/Process.hpp>

#include "DesktopOptionsPro.hpp"

namespace rstudio {
namespace core {
   class Error;

namespace activation {
   class LicenseManager;
}
}
}

namespace rstudio {
namespace desktop {
namespace pro {

class DesktopRemoteLicense : public QObject
{
   Q_OBJECT
public:
   DesktopRemoteLicense();

   void acquireLicense(const core::activation::LicenseManager& licenseManager,
                       int checkLicenseIntervalMS);

public slots:
   void onLicenseManagerExited(int exitCode, QProcess::ExitStatus exitStatus);
   void onReadyReadStdOut();
   void onReadyReadStdErr();
   void onCheckLicense();

private:
   core::Error runLicenseManager(
      const std::string& exe,
      const std::vector<std::string>& args,
      const core::system::ProcessOptions& options,
      const core::system::ProcessCallbacks& cb);

private:
   QProcess* pLicenseManagerProcess_;
   boost::scoped_ptr<QTimer> checkLicenseTimer_;
   core::system::ProcessCallbacks cb_;
};

} // namespace pro
} // namespace desktop
} // namespace rstudio

#endif // DESKTOP_REMOTE_LICENSE_PRO_HPP
