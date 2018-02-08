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
#include "pro/DesktopOfflineActivationDialogPro.hpp"

namespace rstudio {
namespace desktop {

DesktopActivateDialogPro::DesktopActivateDialogPro(QWidget *parent) :
   QDialog(parent),
   ui(new Ui::DesktopActivateDialogPro)
{
   ui->setupUi(this);
   ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(false);
   ui->buttonBox->button(QDialogButtonBox::Ok)->setText(tr("Activate"));

   QPushButton* pOfflineActivate = new QPushButton(tr("Offline Activation..."));
   ui->buttonBox->addButton(pOfflineActivate, QDialogButtonBox::ActionRole);
   connect(pOfflineActivate, &QPushButton::clicked,
           this, &DesktopActivateDialogPro::offlineActivation);

   connect(ui->licenseKeyLineEdit, &QLineEdit::textEdited,
           this, &DesktopActivateDialogPro::textEdited);
}

DesktopActivateDialogPro::~DesktopActivateDialogPro()
{
   delete ui;
}

void DesktopActivateDialogPro::accept()
{
   QString key = ui->licenseKeyLineEdit->text().trimmed();
   core::Error error = desktop::activation().getLicenseManager().activateLicenseKey(
         this,
         key.toUtf8().constData(),
         [this] () { // onSet
            showInfo(this, tr("Request Completed"), tr("RStudio Pro successfully activated."));
            didActivate_ = true;
            close();
         },
         [] () { // onError
         },
         [] () { // onCancel
         });
}

void DesktopActivateDialogPro::textEdited(const QString& text)
{
   QString key = ui->licenseKeyLineEdit->text().trimmed();
   bool haveText = key.length() > 0;
   ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(haveText);
}

bool DesktopActivateDialogPro::didActivate() const
{
   return didActivate_;
}

void DesktopActivateDialogPro::offlineActivation()
{
   QString key = ui->licenseKeyLineEdit->text().trimmed();
   OfflineActivationDialog dialog(this, key);
   dialog.exec();
}

} // desktop
} // rstudio
