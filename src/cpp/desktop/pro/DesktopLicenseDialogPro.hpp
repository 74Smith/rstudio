/*
 * DesktopLicenseDialogPro.hpp
 *
 * Copyright (C) 2009-19 by RStudio, Inc.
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
class LicenseDialog;
}

namespace rstudio {
namespace desktop {

class LicenseDialog : public QDialog
{
   Q_OBJECT

public:
   explicit LicenseDialog(QWidget* pParent, bool showQuitButton);
   ~LicenseDialog() override;

   void accept() override;
   void reject() override;

   bool getQuitApplication() const;

public Q_SLOTS:
   void currentTabChanged(int index);
   void extendTrial();
   void selectLicenseFile();
   void deleteLicenseFile();
   void activate();
   void deactivate();
   void editServer();
   void clearServer();
   void refreshLicenseActivation();
   void editProxy();
   void deactivateOffline();
   void activateTrial();

Q_SIGNALS:

private:
   void updateDisplay();

private:
   Ui::LicenseDialog *ui;
   LicenseCommand licenseInvoker_;
   bool showQuitButton_;
   bool quitApplication_;
};

} // desktop
} // rstudio

#endif // DESKTOP_LICENSE_DIALOG_PRO_HPP
