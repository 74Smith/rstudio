/*
 * DesktopLicensePro.hpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

#ifndef DESKTOP_LICENSE_PRO_HPP
#define DESKTOP_LICENSE_PRO_HPP

#include <QObject>

#include <core/activation/LicenseManager.hpp>

namespace rstudio {
namespace desktop {

class License : public QObject
{
   Q_OBJECT

public:
   License(const core::activation::LicenseManager& licenseManager,
           QWidget* pMainWindow);

   License(const License&) = delete;
   License& operator=(const License&) = delete;

   virtual ~License() = default;

   virtual void acquireLicense() = 0;

   // Update main window, i.e. when initial license was obtained before main
   // window was loaded the pMainWindow is nullptr, but after main window is loaded
   // it is set to non-null
   void setMainWindow(QWidget* pMainWindow);

protected:
   core::activation::LicenseManager licenseManager_;
   QWidget* pMainWindow_ = nullptr;
};

} // desktop
} // rstudio

#endif // DESKTOP_LICENSE_PRO_HPP
