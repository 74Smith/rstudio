/*
 * DesktopLicenseDialogPro.cpp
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

#include "DesktopExtendOfflineTrialDialogPro.hpp"
#include "ui_DesktopExtendOfflineTrialDialogPro.h"

#include <core/FileSerializer.hpp>
#include "DesktopUtils.hpp"
#include "DesktopActivationOverlay.hpp"

namespace rstudio {
namespace desktop {

ExtendOfflineTrialDialog::ExtendOfflineTrialDialog(
      QWidget *parent,
      std::function<void()> onExtended,
      std::function<void()> onError,
      std::function<void()> onCancel) :
   QDialog(parent),
   ui(new Ui::ExtendOfflineTrialDialog),
   onExtended_(onExtended),
   onError_(onError),
   onCancel_(onCancel)
{
   ui->setupUi(this);
   setWindowIcon(QIcon(QString::fromUtf8(":/icons/RStudio.ico")));
   setWindowFlags((windowFlags() | Qt::Dialog) & ~Qt::WindowContextHelpButtonHint);
   setWindowModality(Qt::WindowModal);

   ui->buttonBox->button(QDialogButtonBox::Close)->setAutoDefault(false);
   connect(ui->generateButton, &QPushButton::clicked,
           this, &ExtendOfflineTrialDialog::generate);
   connect(ui->activateButton, &QPushButton::clicked,
           this, &ExtendOfflineTrialDialog::activateFile);
}

ExtendOfflineTrialDialog::~ExtendOfflineTrialDialog()
{
   delete ui;
}

void ExtendOfflineTrialDialog::generate()
{
   core::Error error = desktop::activation().getLicenseEngine().extendOfflineTrialRequest(
      this,
      [this](const QString& requestText) {
         save(requestText);
      },
      [this]() { // onError
         close();
         onError_();
      },
      [this]() { // onCancel
         onCancel_();
      });
   if (error)
   {
      LOG_ERROR(error);
      showError(this, desktop::activation().editionName(),
                tr("Failed to generate offline trial activation."),
                QString::fromStdString(error.summary()));
   }
}

void ExtendOfflineTrialDialog::activateFile()
{
   std::string loadPath =
         core::system::userHomePath().complete("TrialResponse.txt").absolutePathNative();
   QString fileName = QFileDialog::getOpenFileName(
            this, tr("Open Offline Evaluation Activation File"),
            QString::fromStdString(loadPath));
   if (fileName.length() == 0)
      return;

   core::Error error = desktop::activation().getLicenseEngine().extendOfflineTrialFile(
         this, fileName.toUtf8().constData(),
         [this]() {
            close();
            onExtended_();
         },
         [this]() { // onError
            close();
            onError_();
         },
         [this]() { // onCancel
            onCancel_();
         });
   if (error)
   {
      LOG_ERROR(error);
      showError(this, desktop::activation().editionName(),
                tr("Failed to activate offline evaluation."),
                QString::fromStdString(error.summary()));
   }
}

void ExtendOfflineTrialDialog::activateKey()
{
   showError(this, desktop::activation().editionName(), tr("Not implemented."), QString());
}

void ExtendOfflineTrialDialog::reject()
{
   QDialog::reject();
   onCancel_();
}

void ExtendOfflineTrialDialog::save(const QString& requestText)
{
   if (requestText.length() == 0)
      return;

   std::string savePath = core::system::userHomePath().complete("ExtendTrialRequest").absolutePathNative();
   QString fileName = QFileDialog::getSaveFileName(
            this,
            tr("Save Offline Evaluation Extension Request File"),
            QString::fromStdString(savePath),
            tr("Text (*.txt)"));
   if (fileName.length() == 0)
      return;

   core::FilePath outFile(fileName.toUtf8().constData());
   core::Error error = core::writeStringToFile(outFile, requestText.toUtf8().constData());
   if (error)
   {
      LOG_ERROR(error);
      ui->savedFileLabel->setText(QString());
      showError(this, desktop::activation().editionName(),
                tr("Unable to create offline evaluation extension request file."),
                QString::fromStdString(error.summary()));
      return;
   }
   ui->savedFileLabel->setText(fileName);
}

} // desktop
} // rstudio
