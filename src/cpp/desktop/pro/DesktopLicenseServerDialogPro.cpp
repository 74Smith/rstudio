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

DesktopLicenseServerDialogPro::DesktopLicenseServerDialogPro(QWidget *parent) :
   QDialog(parent),
   ui(new Ui::DesktopLicenseServerDialogPro)
{
   ui->setupUi(this);
   ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(false);
   originalServer_ = desktop::activation().getLicenseManager().getLicenseServer().trimmed();
   ui->licenseServerLineEdit->setText(originalServer_);

   connect(ui->licenseServerLineEdit, &QLineEdit::textEdited,
           this, &DesktopLicenseServerDialogPro::textEdited);
}

DesktopLicenseServerDialogPro::~DesktopLicenseServerDialogPro()
{
   delete ui;
}

void DesktopLicenseServerDialogPro::accept()
{
   QString server = ui->licenseServerLineEdit->text().trimmed();
   if (originalServer_ == server)
   {
      didChange_ = false;
      close();
   }

   core::Error error = desktop::activation().getLicenseManager().setLicenseServer(
         this,
         server.toUtf8().constData(),
         [this] () { // onSet
            showInfo(this, tr("Request Completed"), tr("License server set."));
            didChange_ = true;
            close();
         },
         [] () { // onError
         },
         [] () { // onCancel
         });
}

void DesktopLicenseServerDialogPro::textEdited(const QString& text)
{
   QString server = ui->licenseServerLineEdit->text().trimmed();
   bool haveText = server.length() > 0;
   ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(haveText);
}
bool DesktopLicenseServerDialogPro::didChangeServer() const
{
   return didChange_;
}

} // desktop
} // rstudio
