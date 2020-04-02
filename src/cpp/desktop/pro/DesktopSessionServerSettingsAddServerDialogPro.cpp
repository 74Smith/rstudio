/*
 * DesktopSessionServerSettingsAddServerDialogPro.cpp
 *
 * Copyright (C) 2019 by RStudio, PBC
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

#include "DesktopSessionServerSettingsAddPathMappingDialogPro.hpp"

#include <QPushButton>

#include <core/http/URL.hpp>

#include "DesktopUtils.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {

SessionServerSettingsAddServerDialog::SessionServerSettingsAddServerDialog(
   QWidget* parent,
   const std::vector<boost::shared_ptr<SessionServer>>& servers,
   const QString& serverName,
   const QString& serverUrl,
   bool allowPathMapping,
   const std::vector<SessionServerPathMapping>& pathMappings) :
      QDialog(parent),
      servers_(servers),
      serverName_(serverName),
      serverUrl_(serverUrl),
      pathMappings_(pathMappings),
      ui(new Ui::SessionServerSettingsAddServerDialog)
{
   ui->setupUi(this);

   setWindowIcon(QIcon(QString::fromUtf8(":/icons/RStudio.ico")));
   setWindowFlags((windowFlags() | Qt::Dialog | Qt::MSWindowsFixedSizeDialogHint) & ~Qt::WindowContextHelpButtonHint);
   setWindowModality(Qt::WindowModal);

   ui->buttonBox->button(QDialogButtonBox::StandardButton::Ok)->setEnabled(false);
   ui->checkBox->setChecked(false);
   ui->addButton->setEnabled(false);
   ui->modifyButton->setEnabled(false);
   ui->removeButton->setEnabled(false);
   ui->mappingsList->setEnabled(false);

   connect(ui->lineEditServerUrl, &QLineEdit::textChanged,
           this, &SessionServerSettingsAddServerDialog::textEdited);
   connect(ui->checkBox, &QCheckBox::toggled,
           this, &SessionServerSettingsAddServerDialog::checkBoxToggled);
   connect(ui->addButton, &QCheckBox::clicked,
           this, &SessionServerSettingsAddServerDialog::addPathMapping);
   connect(ui->modifyButton, &QCheckBox::clicked,
           this, &SessionServerSettingsAddServerDialog::modifyPathMapping);
   connect(ui->removeButton, &QCheckBox::clicked,
           this, &SessionServerSettingsAddServerDialog::removePathMapping);

   ui->lineEditServerName->setText(serverName);
   ui->lineEditServerUrl->setText(serverUrl);
   ui->checkBox->setChecked(allowPathMapping);

   for (const SessionServerPathMapping& mapping : pathMappings_)
   {
      ui->mappingsList->addItem(labelFromMappingItem(mapping));
   }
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

bool SessionServerSettingsAddServerDialog::getAllowPathMapping() const
{
   return ui->checkBox->isChecked();
}

std::vector<SessionServerPathMapping> SessionServerSettingsAddServerDialog::getPathMappings() const
{
   return pathMappings_;
}

void SessionServerSettingsAddServerDialog::addPathMapping()
{
   SessionServerSettingsAddPathMappingDialog dialog(this, pathMappings_);

   int result = dialog.exec();
   if (result == QDialog::Rejected)
      return;

   std::string localPath = dialog.getLocalPath().toStdString();
   std::string remotePath = dialog.getRemotePath().toStdString();

   SessionServerPathMapping mapping(localPath, remotePath);

   pathMappings_.push_back(mapping);
   ui->mappingsList->addItem(labelFromMappingItem(mapping));
}

void SessionServerSettingsAddServerDialog::modifyPathMapping()
{
   int row = ui->mappingsList->currentRow();
   if (row < 0)
      return;

   SessionServerPathMapping& mapping = pathMappings_.at(row);
   SessionServerSettingsAddPathMappingDialog dialog(this,
                                                    pathMappings_,
                                                    QString::fromStdString(mapping.localPath()),
                                                    QString::fromStdString(mapping.remotePath()));

   int result = dialog.exec();
   if (result == QDialog::Rejected)
      return;

   std::string localPath = dialog.getLocalPath().toStdString();
   std::string remotePath = dialog.getRemotePath().toStdString();

   mapping.setLocalPath(localPath);
   mapping.setRemotePath(remotePath);

   ui->mappingsList->currentItem()->setText(labelFromMappingItem(mapping));
}

void SessionServerSettingsAddServerDialog::removePathMapping()
{
   int selectedIndex = ui->mappingsList->currentRow();
   if (selectedIndex >= 0)
   {
      ui->mappingsList->takeItem(selectedIndex);
      pathMappings_.erase(pathMappings_.begin() + selectedIndex);
   }
}

QString SessionServerSettingsAddServerDialog::labelFromMappingItem(const SessionServerPathMapping& mapping)
{
   QString label = QString::fromStdString(mapping.localPath()) +
                      QStringLiteral(" -> ") +
                      QString::fromStdString(mapping.remotePath());
   return label;
}

void SessionServerSettingsAddServerDialog::accept()
{
   std::string serverName = ui->lineEditServerName->text().toStdString();
   std::string serverUrl = ui->lineEditServerUrl->text().toStdString();

   // validate the server url
   http::URL url(serverUrl);
   if (!url.isValid())
   {
      // url not valid - inform the user and prevent the dialog from closing
      showInvalidUrlError();
      return;
   }

   SessionServer server(serverName, serverUrl);

   // if the server already exists, do not allow it to be saved again
   // we only check this if the server settings have actually been modified
   if (serverName != serverName_.toStdString() || serverUrl != serverUrl_.toStdString())
   {
      auto serverEquals = [&](const boost::shared_ptr<SessionServer>& pServer)
      {
         return *pServer == server || pServer->label() == server.label();
      };

      auto iter = std::find_if(servers_.begin(),
                               servers_.end(),
                               serverEquals);
      if (iter != servers_.end())
      {
         // duplicate exists - do not allow the user to save
         showServerExistsError();
         return;
      }
   }

   // attempt to connect to the server
   Error error = server.test();
   if (error)
   {
      LOG_ERROR(error);

      // cannot connect to the server - ask the user if they want to save the settings anyway
      if (showInvalidServerError(error))
      {
         QDialog::accept();
         return;
      }
      else
      {
         return;
      }
   }

   // settings are valid - allow the dialog to finish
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

void SessionServerSettingsAddServerDialog::checkBoxToggled(bool enabled)
{
   ui->mappingsList->setEnabled(enabled);
   ui->addButton->setEnabled(enabled);
   ui->modifyButton->setEnabled(enabled);
   ui->removeButton->setEnabled(enabled);
}

void SessionServerSettingsAddServerDialog::showInvalidUrlError()
{
   showError(this,
             QString::fromUtf8("Invalid URL"),
             QString::fromUtf8("The Server URL you have entered is invalid"),
             QString());
}

void SessionServerSettingsAddServerDialog::showServerExistsError()
{
   showError(this,
             QString::fromUtf8("Duplicate Server"),
             QString::fromUtf8("The Server information you have entered "
                                  "already exists as a saved server"),
             QString());
}

bool SessionServerSettingsAddServerDialog::showInvalidServerError(const Error& error)
{
   return showYesNoDialog(QMessageBox::Icon::Warning,
                          this,
                          QString::fromUtf8("Invalid Session Server"),
                          QString::fromUtf8("Could not connect to the server. "
                                               "Would you like to save the settings anyway?"),
                          QString::fromStdString(error.getProperty("description")),
                          false);
}

} // desktop
} // rstudio
