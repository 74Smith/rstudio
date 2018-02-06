/*
 * DesktopActivateDialogPro.cpp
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

#include "DesktopActivateDialogPro.hpp"
#include "ui_DesktopActivateDialogPro.h"

#include <QPushButton>
#include "DesktopActivationOverlay.hpp"
#include "DesktopUtils.hpp"

namespace rstudio {
namespace desktop {

void showActivateDialog(QWidget* pParent)
{
   DesktopActivateDialogPro dialog(pParent);
   dialog.exec();
}

DesktopActivateDialogPro::DesktopActivateDialogPro(QWidget *parent) :
   QDialog(parent),
   ui(new Ui::DesktopActivateDialogPro)
{
   ui->setupUi(this);
   ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(false);
   connect(ui->licenseKeyLineEdit, &QLineEdit::textEdited,
           this, &DesktopActivateDialogPro::textEdited);
}

DesktopActivateDialogPro::~DesktopActivateDialogPro()
{
   delete ui;
}

void DesktopActivateDialogPro::accept()
{
   core::Error error = desktop::activation().getLicenseManager().activateLicenseKey(
         this,
         ui->licenseKeyLineEdit->text().toUtf8().constData(),
         [this] () { // onSet
            showInfo(this, tr("Request Completed"), tr("RStudio Pro successfully activated."));
            close();
         },
         [] () { // onError
         },
         [] () { // onCancel
         });
}

void DesktopActivateDialogPro::textEdited(const QString& text)
{
   bool haveText = ui->licenseKeyLineEdit->text().length() > 0;
   ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(haveText);
}

} // desktop
} // rstudio
