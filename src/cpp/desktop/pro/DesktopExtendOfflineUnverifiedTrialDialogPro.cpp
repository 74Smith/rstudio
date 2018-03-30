/*
 * DesktopExtendOfflineUnverifiedTrialDialogPro.cpp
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

#include "DesktopExtendOfflineUnverifiedTrialDialogPro.hpp"
#include "ui_DesktopExtendOfflineUnverifiedTrialDialogPro.h"

#include <QPushButton>
#include "DesktopActivationOverlay.hpp"
#include "DesktopUtils.hpp"
#include "pro/DesktopOfflineActivationDialogPro.hpp"

namespace rstudio {
namespace desktop {

ExtendOfflineUnverifiedTrialDialog::ExtendOfflineUnverifiedTrialDialog(
      QWidget *parent,
      std::function<void()> onExtended,
      std::function<void()> onError,
      std::function<void()> onCancel) :
   QDialog(parent),
   ui(new Ui::ExtendOfflineUnverifiedTrialDialog),
   onExtended_(onExtended),
   onError_(onError),
   onCancel_(onCancel)
{
   ui->setupUi(this);
   setWindowIcon(QIcon(QString::fromUtf8(":/icons/RStudio.ico")));
   setWindowFlags((windowFlags() | Qt::Dialog) & ~Qt::WindowContextHelpButtonHint);
   setWindowModality(Qt::WindowModal);
   ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(false);
   ui->buttonBox->button(QDialogButtonBox::Ok)->setText(tr("Extend"));

   connect(ui->licenseKeyLineEdit, &QLineEdit::textEdited,
           this, &ExtendOfflineUnverifiedTrialDialog::textEdited);
}

ExtendOfflineUnverifiedTrialDialog::~ExtendOfflineUnverifiedTrialDialog()
{
   delete ui;
}

void ExtendOfflineUnverifiedTrialDialog::accept()
{
   QString key = ui->licenseKeyLineEdit->text().trimmed();
   core::Error error = desktop::activation().getLicenseEngine().extendOfflineTrialKey(
         this,
         key.toUtf8().constData(),
         [this] () { // onExtended
            showInfo(this, desktop::activation().editionName(),
                     tr("%1 evaluation successfully extended.").arg(desktop::activation().editionName()),
                     QString());
            close();
            onExtended_();
         },
         [this] () { // onError
            close();
            onError_();
         },
         [this] () { // onCancel
            onCancel_();
         });
}

void ExtendOfflineUnverifiedTrialDialog::reject()
{
   QDialog::reject();
   onCancel_();
}

void ExtendOfflineUnverifiedTrialDialog::textEdited(const QString& text)
{
   Q_UNUSED(text);
   QString key = ui->licenseKeyLineEdit->text().trimmed();
   bool haveText = key.length() > 0;
   ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(haveText);
}

} // desktop
} // rstudio
