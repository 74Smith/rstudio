/*
 * DesktopLicenseServerDialogPro.cpp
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

#include "DesktopLicenseServerDialogPro.hpp"
#include "ui_DesktopLicenseServerDialogPro.h"
#include "DesktopActivationOverlay.hpp"
#include <QPushButton>
#include <DesktopUtils.hpp>

namespace rstudio {
namespace desktop {

LicenseServerDialog::LicenseServerDialog(QWidget *parent) :
   QDialog(parent),
   ui(new Ui::LicenseServerDialog)
{
   ui->setupUi(this);
   setWindowModality(Qt::WindowModal);
   ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(false);
   originalServer_ = desktop::activation().getLicenseEngine().getLicenseServer().trimmed();
   ui->licenseServerLineEdit->setText(originalServer_);

   connect(ui->licenseServerLineEdit, &QLineEdit::textEdited,
           this, &LicenseServerDialog::textEdited);
}

LicenseServerDialog::~LicenseServerDialog()
{
   delete ui;
}

void LicenseServerDialog::accept()
{
   QString server = ui->licenseServerLineEdit->text().trimmed();
   if (originalServer_ == server)
   {
      didChange_ = false;
      close();
   }

   core::Error error = desktop::activation().getLicenseEngine().setLicenseServer(
         this,
         server.toUtf8().constData(),
         [this] () { // onSet
            showInfo(this, tr("Request Completed"), tr("License server set."), QString());
            didChange_ = true;
            close();
         },
         [] () { // onError
         },
         [] () { // onCancel
         });
}

void LicenseServerDialog::textEdited(const QString& text)
{
   QString server = ui->licenseServerLineEdit->text().trimmed();
   bool haveText = server.length() > 0;
   ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(haveText);
}
bool LicenseServerDialog::didChangeServer() const
{
   return didChange_;
}

} // desktop
} // rstudio
