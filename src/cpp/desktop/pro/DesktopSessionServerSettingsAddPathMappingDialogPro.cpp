/*
 * DesktopSessionServerSettingsAddPathMappingDialogPro.cpp
 *
 * Copyright (C) 2019 by RStudio, Inc.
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

#include "DesktopSessionServerSettingsAddPathMappingDialogPro.hpp"
#include "ui_DesktopSessionServerSettingsAddPathMappingDialogPro.h"

#include <QPushButton>

#include <core/http/URL.hpp>

#include "DesktopUtils.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {

SessionServerSettingsAddPathMappingDialog::SessionServerSettingsAddPathMappingDialog(
   QWidget* parent,
   const std::vector<SessionServerPathMapping>& mappings,
   const QString& localPath,
   const QString& remotePath) :
      QDialog(parent),
      localPath_(localPath),
      mappings_(mappings),
      ui(new Ui::SessionServerSettingsAddPathMappingDialog)
{
   ui->setupUi(this);

   setWindowIcon(QIcon(QString::fromUtf8(":/icons/RStudio.ico")));
   setWindowFlags((windowFlags() | Qt::Dialog | Qt::MSWindowsFixedSizeDialogHint) & ~Qt::WindowContextHelpButtonHint);
   setWindowModality(Qt::WindowModal);

   ui->buttonBox->button(QDialogButtonBox::StandardButton::Ok)->setEnabled(false);

   connect(ui->pushButton, &QPushButton::clicked,
           this, &SessionServerSettingsAddPathMappingDialog::browseFolder);
   connect(ui->lineEditLocalPath, &QLineEdit::textChanged,
           this, &SessionServerSettingsAddPathMappingDialog::textEdited);
   connect(ui->lineEditRemotePath, &QLineEdit::textChanged,
           this, &SessionServerSettingsAddPathMappingDialog::textEdited);

   ui->lineEditLocalPath->setText(localPath);
   ui->lineEditRemotePath->setText(remotePath);
}

SessionServerSettingsAddPathMappingDialog::~SessionServerSettingsAddPathMappingDialog()
{
   delete ui;
}

QString SessionServerSettingsAddPathMappingDialog::getLocalPath() const
{
   return ui->lineEditLocalPath->text();
}

QString SessionServerSettingsAddPathMappingDialog::getRemotePath() const
{
   return ui->lineEditRemotePath->text();
}

void SessionServerSettingsAddPathMappingDialog::accept()
{
   std::string localPath = ui->lineEditLocalPath->text().toStdString();

   // ensure the path exists
   FilePath path(localPath);
   if (!path.exists())
   {
      showInvalidPathError();
      return;
   }

   // ensure no such mapping exists if the value has been changed
   if (ui->lineEditLocalPath->text() != localPath_)
   {
      for (const SessionServerPathMapping& mapping : mappings_)
      {
         if (mapping.localPath() == localPath)
         {
            showMappingExistsError();
            return;
         }
      }
   }

   // settings are valid - allow the dialog to finish
   QDialog::accept();
}

void SessionServerSettingsAddPathMappingDialog::reject()
{
   QDialog::reject();
}

void SessionServerSettingsAddPathMappingDialog::browseFolder()
{
   QString folder = desktop::browseDirectory(QStringLiteral("Select a local path"),
                                             QStringLiteral("Ok"),
                                             ui->lineEditLocalPath->text(),
                                             this);
   if (folder.size() > 0)
      ui->lineEditLocalPath->setText(resolveAliasedPath(folder));
}

void SessionServerSettingsAddPathMappingDialog::textEdited(const QString&)
{
   // only enable the ok button if there is text in both text boxes
   bool enableButton = ui->lineEditLocalPath->text().size() > 0 &&
                       ui->lineEditRemotePath->text().size() > 0;
   ui->buttonBox->button(QDialogButtonBox::StandardButton::Ok)->setEnabled(enableButton);
}

void SessionServerSettingsAddPathMappingDialog::showInvalidPathError()
{
   showError(this,
             QString::fromUtf8("Invalid Path"),
             QString::fromUtf8("The local path you have entered does not exist"),
             QString());
}

void SessionServerSettingsAddPathMappingDialog::showMappingExistsError()
{
   showError(this,
             QString::fromUtf8("Duplicate Path Mapping"),
             QString::fromUtf8("The path mapping you have entered "
                                  "already exists as a saved path mapping. Each local path "
                                  "may only be specified once."),
             QString());
}

} // desktop
} // rstudio
