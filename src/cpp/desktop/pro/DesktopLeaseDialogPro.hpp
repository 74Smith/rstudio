/*
 * DesktopLeaseDialogPro.hpp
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
#ifndef DESKTOP_LEASE_DIALOG_PRO_HPP
#define DESKTOP_LEASE_DIALOG_PRO_HPP

#include <QDialog>
#include <QElapsedTimer>

#include <core/activation/LicenseError.hpp>

namespace Ui {
class LeaseDialog;
}

namespace rstudio {
namespace desktop {

class RemoteLicense;

/**
 * Dialog shown when floating license lease is not available. Tells user that
 * the program will keep retrying. User can also Quit RStudio, or show the
 * Manage License dialog (e.g. they need to change their license server settings).
 *
 * Dialog will close automatically once a lease is obtained.
 */
class LeaseDialog : public QDialog
{
   Q_OBJECT

public:
   explicit LeaseDialog(RemoteLicense* pRemoteLicense, QWidget *parent = nullptr);
   ~LeaseDialog() override;

   void reject() override;

public Q_SLOTS:
   void quit();
   void showLicenseDialog();

public:
   void updateStatus(core::activation::LicError code);

private:
   Ui::LeaseDialog *ui;
   RemoteLicense* pRemoteLicense_;
   QElapsedTimer leaseAcquisitionElapsedTimer_;
};

} // desktop
} // rstudio

#endif // DESKTOP_LEASE_DIALOG_PRO_HPP
