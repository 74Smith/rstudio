/*
 * DesktopSessionServerSettingsAddServerDialogPro.cpp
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

#include "DesktopSessionServerSettingsAddServerDialogPro.hpp"
#include "ui_DesktopSessionServerSettingsAddServerDialogPro.h"

#include <QPushButton>

#include <core/http/URL.hpp>
#include "DesktopUtils.hpp"

namespace rstudio {
namespace desktop {

SessionServerSettingsAddServerDialog::SessionServerSettingsAddServerDialog(
   QWidget* parent,
   const QString& serverName,
   const QString& serverUrl) :
      QDialog(parent),
      ui(new Ui::SessionServerSettingsAddServerDialog)
{
   ui->setupUi(this);

   setWindowIcon(QIcon(QString::fromUtf8(":/icons/RStudio.ico")));
   setWindowFlags((windowFlags() | Qt::Dialog | Qt::MSWindowsFixedSizeDialogHint) & ~Qt::WindowContextHelpButtonHint);
   setWindowModality(Qt::WindowModal);

   ui->buttonBox->button(QDialogButtonBox::StandardButton::Ok)->setEnabled(false);

   connect(ui->lineEditServerUrl, &QLineEdit::textChanged,
           this, &SessionServerSettingsAddServerDialog::textEdited);

   ui->lineEditServerName->setText(serverName);
   ui->lineEditServerUrl->setText(serverUrl);
}

SessionServerSettingsAddServerDialog::~SessionServerSettingsAddServerDialog()
{
   delete ui;
}

QString SessionServerSettingsAddServerDialog::getServerName() const
{
   return ui->lineEditServerName->text();
}

QString SessionServerSettingsAddServerDialog::getServerUrl() const
{
   return ui->lineEditServerUrl->text();
}

void SessionServerSettingsAddServerDialog::accept()
{
   // validate the server url
   core::http::URL url(ui->lineEditServerUrl->text().toStdString());
   if (!url.isValid())
   {
      // url not valid - inform the user and prevent the dialog from closing
      showErrorMessage();
      return;
   }

   // url is valid - allow the dialog to finish
   QDialog::accept();
}

void SessionServerSettingsAddServerDialog::reject()
{
   QDialog::reject();
}

void SessionServerSettingsAddServerDialog::textEdited(const QString& text)
{
   // only enable the ok button if there is text in the server url field
   ui->buttonBox->button(QDialogButtonBox::StandardButton::Ok)->setEnabled(text.length() > 0);
}

void SessionServerSettingsAddServerDialog::showErrorMessage()
{
   QMessageBox errorMsg(QMessageBox::Icon::Critical,
                        QString::fromUtf8("Invalid URL"),
                        QString::fromUtf8("The Server URL you have entered is invalid"),
                        QMessageBox::StandardButton::Ok,
                        this);
   errorMsg.setModal(true);
   errorMsg.setWindowModality(Qt::WindowModal);
   errorMsg.exec();
}

} // desktop
} // rstudio
