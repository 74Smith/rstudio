/*
 * DesktopLicenseDialogPro.hpp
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

#ifndef DESKTOP_LICENSE_DIALOG_PRO_HPP
#define DESKTOP_LICENSE_DIALOG_PRO_HPP

#include <QDialog>

#include "pro/DesktopLicenseCommandPro.hpp"

namespace Ui {
class DesktopLicenseDialogPro;
}

namespace rstudio {
namespace desktop {

class DesktopLicenseDialogPro : public QDialog
{
   Q_OBJECT

public:
   explicit DesktopLicenseDialogPro(QWidget* pParent = nullptr);
   ~DesktopLicenseDialogPro() override;

public Q_SLOTS:
   void currentTabChanged(int index);
   void extendTrial();
   void activate();
   void licenseServer();
   void deactivate();
   void editServer();
   void clearServer();

Q_SIGNALS:

private:
   void updateDisplay();

private:
   Ui::DesktopLicenseDialogPro *ui;
   DesktopLicenseCommand licenseInvoker_;
};

} // desktop
} // rstudio

#endif // DESKTOP_LICENSE_DIALOG_PRO_HPP
