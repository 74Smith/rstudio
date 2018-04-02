/*
 * DesktopLeaseDialogPro.cpp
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

#include "DesktopLeaseDialogPro.hpp"

#include <QPushButton>

#include "DesktopActivationOverlay.hpp"
#include "pro/DesktopRemoteLicensePro.hpp"
#include "pro/DesktopUtilsPro.hpp"
#include "ui_DesktopLeaseDialogPro.h"

namespace rstudio {
namespace desktop {

LeaseDialog::LeaseDialog(RemoteLicense* pRemoteLicense, QWidget *parent) :
   QDialog(parent),
   ui(new Ui::LeaseDialog),
   pRemoteLicense_(pRemoteLicense)
{
   ui->setupUi(this);
   setWindowIcon(QIcon(QString::fromUtf8(":/icons/RStudio.ico")));
   setWindowFlags((windowFlags() | Qt::Dialog) & ~Qt::WindowContextHelpButtonHint);

   QPushButton* pQuitButton = new QPushButton(tr("Quit"));
   pQuitButton->setDefault(true);
   ui->buttonBox->addButton(pQuitButton, QDialogButtonBox::RejectRole);
   connect(pQuitButton, &QPushButton::clicked, this, &LeaseDialog::quit);

   QPushButton* pManageLicenseButton = new QPushButton(tr("License Settings..."));
   ui->buttonBox->addButton(pManageLicenseButton, QDialogButtonBox::ActionRole);
   connect(pManageLicenseButton, &QPushButton::clicked, this, &LeaseDialog::showLicenseDialog);
   leaseAcquisitionElapsedTimer_.restart();
}

LeaseDialog::~LeaseDialog()
{
   delete ui;
}

void LeaseDialog::reject()
{
   // closing via [x] or hitting ESC should trigger Quit
   quit();
   return;
}

void LeaseDialog::quit()
{
   desktop::activation().emitLaunchError();
}

void LeaseDialog::showLicenseDialog()
{
   preventAppQuitOnLastWindowClosed();
   pRemoteLicense_->releaseLicense();
   accept();
   desktop::activation().showLicenseDialog(true);
}

void LeaseDialog::updateStatus(core::activation::LicError code)
{
   QString lastResult;
   switch (code)
   {
   case core::activation::LicError::INET:
   case core::activation::LicError::INET_DELAYED:
   case core::activation::LicError::INET_TIMEOUT:
      lastResult = tr("Unable to connect to license server. Retrying...");
      break;

   case core::activation::LicError::NO_FREE_LEASES:
      lastResult = tr("No available license leases. Waiting for one to become available...");
      break;

   default:
      lastResult = QString(tr("Still trying (result = %1)...").arg(static_cast<int>(code)));
      break;
   }

   qint64 elapsedTime = leaseAcquisitionElapsedTimer_.elapsed();
   qint64 seconds = elapsedTime / 1000;

   QString msg = QString(tr("Elapsed wait time (seconds):  %1").arg(seconds));

   ui->labelMiddle->setText(lastResult);
   ui->labelBottom->setText(msg);
}

} // desktop
} // rstudio
