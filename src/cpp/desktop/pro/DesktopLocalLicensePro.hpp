/*
 * DesktopLocalLicensePro.hpp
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

#ifndef DESKTOP_LOCAL_LICENSE_PRO_HPP
#define DESKTOP_LOCAL_LICENSE_PRO_HPP

#include <QObject>
#include <QTimer>

#include <boost/scoped_ptr.hpp>

#include <core/activation/LicenseManager.hpp>

namespace rstudio {
namespace desktop {

/**
 * Validates a local (product-key based) license, and periodically rechecks it.
 */
class DesktopLocalLicense : public QObject
{
   Q_OBJECT
public:
   DesktopLocalLicense();

   void acquireLicense(const core::activation::LicenseManager& licenseManager,
                       bool firstSession);

private Q_SLOTS:
   void onUpdateLicenseState();

private:
   bool updateLicenseState();

private:
   core::activation::LicenseManager licenseManager_;
   boost::scoped_ptr<QTimer> pUpdateLicenseTimer_;
};

} // namespace desktop
} // namespace rstudio

#endif // DESKTOP_LOCAL_LICENSE_PRO_HPP
