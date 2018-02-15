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

ActivateDialog::ActivateDialog(QWidget *parent) :
   QDialog(parent),
   ui(new Ui::ActivateDialog)
{
   ui->setupUi(this);
   setWindowModality(Qt::WindowModal);
   ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(false);
   ui->buttonBox->button(QDialogButtonBox::Ok)->setText(tr("Activate"));

   QPushButton* pOfflineActivate = new QPushButton(tr("Offline Activation..."));
   ui->buttonBox->addButton(pOfflineActivate, QDialogButtonBox::ActionRole);
   connect(pOfflineActivate, &QPushButton::clicked,
           this, &ActivateDialog::offlineActivation);

   connect(ui->licenseKeyLineEdit, &QLineEdit::textEdited,
           this, &ActivateDialog::textEdited);
}

ActivateDialog::~ActivateDialog()
{
   delete ui;
}

void ActivateDialog::accept()
{
   QString key = ui->licenseKeyLineEdit->text().trimmed();
   core::Error error = desktop::activation().getLicenseEngine().activateLicenseKey(
         this,
         key.toUtf8().constData(),
         [this] () { // onSet
            showInfo(this, tr("Request Completed"), tr("RStudio Pro successfully activated."), QString());
            didActivate_ = true;
            close();
         },
         [] () { // onError
         },
         [] () { // onCancel
         });
}

void ActivateDialog::textEdited(const QString& text)
{
   QString key = ui->licenseKeyLineEdit->text().trimmed();
   bool haveText = key.length() > 0;
   ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(haveText);
}

bool ActivateDialog::didActivate() const
{
   return didActivate_;
}

void ActivateDialog::offlineActivation()
{
   QString key = ui->licenseKeyLineEdit->text().trimmed();
   OfflineActivationDialog dialog(this, key);
   dialog.exec();
}

} // desktop
} // rstudio
