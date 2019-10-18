/*
 * DesktopOfflineDeactivationDialogPro.cpp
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

#include "DesktopOfflineDeactivationDialogPro.hpp"
#include "ui_DesktopOfflineDeactivationDialogPro.h"

#include <core/FileSerializer.hpp>
#include "DesktopUtils.hpp"
#include "DesktopActivationOverlay.hpp"

namespace rstudio {
namespace desktop {

OfflineDeactivationDialog::OfflineDeactivationDialog(
      QWidget *parent,
      std::function<void(const core::FilePath&)> onDeactivated,
      std::function<void()> onError,
      std::function<void()> onCancel) :
   QDialog(parent),
   ui(new Ui::OfflineDeactivationDialog),
   onDeactivated_(onDeactivated),
   onError_(onError),
   onCancel_(onCancel)

{
   ui->setupUi(this);
   setWindowIcon(QIcon(QString::fromUtf8(":/icons/RStudio.ico")));
   setWindowFlags((windowFlags() | Qt::Dialog) & ~Qt::WindowContextHelpButtonHint);
   setWindowModality(Qt::WindowModal);

   ui->buttonBox->button(QDialogButtonBox::Close)->setAutoDefault(false);

   connect(ui->deactivateButton, &QPushButton::clicked,
           this, &OfflineDeactivationDialog::deactivate);
}

OfflineDeactivationDialog::~OfflineDeactivationDialog()
{
   delete ui;
}

void OfflineDeactivationDialog::deactivate()
{
   core::Error error = desktop::activation().getLicenseEngine().deactivateOffline(
      this,
      [this](const QString& requestText) {
         core::FilePath savePath = save(requestText);
         if (savePath.exists())
         {
            close();
            onDeactivated_(savePath);
         }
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
      showError(this, desktop::activation().editionName(), tr("Failed to generate offline deactivation."),
                QString::fromStdString(error.getSummary()));
      onError_();
   }
}

void OfflineDeactivationDialog::reject()
{
   QDialog::reject();
   onCancel_();
}

core::FilePath OfflineDeactivationDialog::save(const QString& requestText)
{
   if (requestText.length() == 0)
      return core::FilePath();

   std::string savePath = core::system::userHomePath().completePath("offline-deactivate-request").getAbsolutePathNative();
   QString fileName = QFileDialog::getSaveFileName(
            this,
            tr("Save Offline Request File"),
            QString::fromStdString(savePath),
            tr("Text (*.txt)"));
   if (fileName.length() == 0)
      return core::FilePath();

   core::FilePath outFile(fileName.toUtf8().constData());
   core::Error error = core::writeStringToFile(outFile, requestText.toUtf8().constData());
   if (error)
   {
      LOG_ERROR(error);
      showError(this, desktop::activation().editionName(), tr("Unable to create offline request file."),
                QString::fromStdString(error.getSummary()));
      return core::FilePath();
   }
   return outFile;
}

} // desktop
} // rstudio
