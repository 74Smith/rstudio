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

} // desktop
} // rstudio
