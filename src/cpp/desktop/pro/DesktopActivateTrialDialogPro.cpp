/*
 * DesktopActivateTrialDialogPro.cpp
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

#include "DesktopActivateTrialDialogPro.hpp"
#include "ui_DesktopActivateTrialDialogPro.h"

#include <core/FileSerializer.hpp>
#include "DesktopUtils.hpp"
#include "DesktopActivationOverlay.hpp"

namespace rstudio {
namespace desktop {

ActivateTrialDialog::ActivateTrialDialog(
      QWidget *parent,
      std::function<void()> onActivated,
      std::function<void()> onError,
      std::function<void()> onCancel) :
   QDialog(parent),
   ui(new Ui::ActivateTrialDialog),
   onActivated_(onActivated),
   onError_(onError),
   onCancel_(onCancel)
{
   ui->setupUi(this);
   setWindowIcon(QIcon(QString::fromUtf8(":/icons/RStudio.ico")));
   setWindowFlags((windowFlags() | Qt::Dialog) & ~Qt::WindowContextHelpButtonHint);
   setWindowModality(Qt::WindowModal);

   ui->buttonBox->button(QDialogButtonBox::Close)->setAutoDefault(false);
   connect(ui->generateButton, &QPushButton::clicked,
           this, &ActivateTrialDialog::generate);
   connect(ui->activateButton, &QPushButton::clicked,
           this, &ActivateTrialDialog::activate);
}

ActivateTrialDialog::~ActivateTrialDialog()
{
   delete ui;
}

void ActivateTrialDialog::generate()
{
   core::Error error = desktop::activation().getLicenseEngine().activateOfflineTrialRequest(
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
                QString::fromStdString(error.getSummary()));
   }
}

void ActivateTrialDialog::activate()
{
   std::string loadPath =
         core::system::userHomePath().completePath("TrialResponse.txt").getAbsolutePathNative();
   QString fileName = QFileDialog::getOpenFileName(
            this, tr("Open Offline Evaluation Activation File"),
            QString::fromStdString(loadPath));
   if (fileName.length() == 0)
      return;

   core::Error error = desktop::activation().getLicenseEngine().activateOfflineTrial(
         this, fileName.toUtf8().constData(),
         [this]() {
            close();
            onActivated_();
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
      showError(this, desktop::activation().editionName(), tr("Failed to activate offline evaluation."),
                QString::fromStdString(error.getSummary()));
   }
}

void ActivateTrialDialog::reject()
{
   QDialog::reject();
   onCancel_();
}

void ActivateTrialDialog::save(const QString& requestText)
{
   if (requestText.length() == 0)
      return;

   std::string savePath = core::system::userHomePath().completePath("TrialRequest").getAbsolutePathNative();
   QString fileName = QFileDialog::getSaveFileName(
            this,
            tr("Save Offline Evaluation Request File"),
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
                tr("Unable to create offline evaluation request file."),
                QString::fromStdString(error.getSummary()));
      return;
   }
   ui->savedFileLabel->setText(fileName);
}

} // desktop
} // rstudio
