/*
 * DesktopOfflineActivationDialogPro.cpp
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

#include "DesktopOfflineActivationDialogPro.hpp"
#include "ui_DesktopOfflineActivationDialogPro.h"

#include "DesktopUtils.hpp"
#include "DesktopActivationOverlay.hpp"

namespace rstudio {
namespace desktop {

OfflineActivationDialog::OfflineActivationDialog(
      QWidget *parent,
      const QString& key,
      std::function<void()> onActivated,
      std::function<void()> onError,
      std::function<void()> onCancel) :
   QDialog(parent),
   ui(new Ui::OfflineActivationDialog),
   onActivated_(onActivated),
   onError_(onError),
   onCancel_(onCancel)

{
   ui->setupUi(this);
   setWindowModality(Qt::WindowModal);

   ui->buttonBox->button(QDialogButtonBox::Close)->setAutoDefault(false);
   ui->licenseKeyLineEdit->setText(key.trimmed());
   ui->generateButton->setEnabled(ui->licenseKeyLineEdit->text().length() > 0);

   connect(ui->generateButton, &QPushButton::clicked,
           this, &OfflineActivationDialog::generate);
   connect(ui->activateButton, &QPushButton::clicked,
           this, &OfflineActivationDialog::activate);

   connect(ui->licenseKeyLineEdit, &QLineEdit::textEdited,
           this, &OfflineActivationDialog::keyTextEdited);
}

OfflineActivationDialog::~OfflineActivationDialog()
{
   delete ui;
}

void OfflineActivationDialog::keyTextEdited(const QString& text)
{
   ui->generateButton->setEnabled(ui->licenseKeyLineEdit->text().trimmed().length() > 0);
}

void OfflineActivationDialog::generate()
{
   core::Error error = desktop::activation().getLicenseEngine().activateOfflineRequest(
      this, ui->licenseKeyLineEdit->text().trimmed(),
      [this](const QString& requestText) {
         save(requestText);
      },
      [this]() { // onError
      },
      [this]() { // onCancel
      });
   if (error)
   {
      LOG_ERROR(error);
   }
}

void OfflineActivationDialog::activate()
{
   showInfo(this, tr("Not Implemented"), tr("Work in progress, you clicked activate"), QString());
}

void OfflineActivationDialog::accept()
{
   QDialog::accept();
   onActivated_();
}

void OfflineActivationDialog::reject()
{
   QDialog::reject();
   onCancel_();
}

void OfflineActivationDialog::save(const QString& requestText)
{
   if (requestText.length() == 0)
      return;

   std::string savePath = core::system::userHomePath().complete("rstudio-offline").absolutePathNative();
   QString fileName = QFileDialog::getSaveFileName(
            this,
            tr("Save Offline Request File"),
            QString::fromStdString(savePath),
            tr("Text (*.txt)"));
   if (fileName.length() == 0)
      return;



}

} // desktop
} // rstudio
