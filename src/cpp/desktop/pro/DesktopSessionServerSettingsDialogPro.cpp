/*
 * DesktopSessionServerSettingsDialogPro.cpp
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

#include "DesktopSessionServerSettingsDialogPro.hpp"
#include "ui_DesktopSessionServerSettingsDialogPro.h"

#include "DesktopSessionServerSettingsAddServerDialogPro.hpp"
#include "DesktopUtils.hpp"

#include <boost/make_shared.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace desktop {

SessionServerSettingsDialog::SessionServerSettingsDialog(QWidget* parent) :
   QDialog(parent),
   ui(new Ui::SessionServerSettingsDialog),
   dirty_(false)
{
   ui->setupUi(this);

   setWindowIcon(QIcon(QString::fromUtf8(":/icons/RStudio.ico")));
   setWindowFlags((windowFlags() | Qt::Dialog | Qt::MSWindowsFixedSizeDialogHint) & ~Qt::WindowContextHelpButtonHint);

   ui->modifyButton->setEnabled(false);
   ui->removeButton->setEnabled(false);
   ui->setDefaultButton->setEnabled(false);
   ui->testButton->setEnabled(false);

   QStringList newSessionList;
   newSessionList.append(QString::fromUtf8("Ask"));
   newSessionList.append(QString::fromUtf8("Locally"));
   newSessionList.append(QString::fromUtf8("On the server"));
   ui->startNewSessionsCombo->addItems(newSessionList);
   ui->startNewSessionsCombo->setCurrentIndex(0);

   QStringList closeSessionsList;
   closeSessionsList.append(QString::fromUtf8("Ask"));
   closeSessionsList.append(QString::fromUtf8("Always"));
   closeSessionsList.append(QString::fromUtf8("Never"));
   ui->closeRemoteSessionsCombo->addItems(closeSessionsList);
   ui->closeRemoteSessionsCombo->setCurrentIndex(2);

   connect(ui->addButton, &QPushButton::clicked,
           this, &SessionServerSettingsDialog::addServer);
   connect(ui->modifyButton, &QPushButton::clicked,
           this, &SessionServerSettingsDialog::modifyServer);
   connect(ui->removeButton, &QPushButton::clicked,
           this, &SessionServerSettingsDialog::removeServer);
   connect(ui->setDefaultButton, &QPushButton::clicked,
           this, &SessionServerSettingsDialog::setDefaultServer);
   connect(ui->testButton, &QPushButton::clicked,
           this, &SessionServerSettingsDialog::testServer);
   connect(ui->serversList, &QListWidget::currentRowChanged,
           this, &SessionServerSettingsDialog::serverSelectionChanged);

   loadSettings();
}

SessionServerSettingsDialog::~SessionServerSettingsDialog()
{
   delete ui;
}

void SessionServerSettingsDialog::loadSettings()
{
   for (const SessionServer& server : sessionServerSettings().servers())
   {
      boost::shared_ptr<SessionServer> pServerCopy = boost::shared_ptr<SessionServer>(new SessionServer(server));
      servers_.push_back(pServerCopy);
      insertServerItem(pServerCopy);
   }

   switch (sessionServerSettings().sessionLocation())
   {
      case SessionLocation::Ask:
         ui->startNewSessionsCombo->setCurrentIndex(0);
         break;
      case SessionLocation::Locally:
         ui->startNewSessionsCombo->setCurrentIndex(1);
         break;
      case SessionLocation::Server:
         ui->startNewSessionsCombo->setCurrentIndex(2);
         break;
   }

   switch (sessionServerSettings().closeServerSessionsOnExit())
   {
      case CloseServerSessions::Ask:
         ui->closeRemoteSessionsCombo->setCurrentIndex(0);
         break;
      case CloseServerSessions::Always:
         ui->closeRemoteSessionsCombo->setCurrentIndex(1);
         break;
      case CloseServerSessions::Never:
         ui->closeRemoteSessionsCombo->setCurrentIndex(2);
         break;
   }

   if (sessionServerSettings().configSource() == ConfigSource::Admin)
   {
      // lock the settings if they are admin-specified
      ui->addButton->setEnabled(false);
      ui->closeRemoteSessionsCombo->setEnabled(false);
      ui->modifyButton->setEnabled(false);
      ui->removeButton->setEnabled(false);
      ui->setDefaultButton->setEnabled(false);
      ui->startNewSessionsCombo->setEnabled(false);
   }
}

void SessionServerSettingsDialog::addServer()
{
   SessionServerSettingsAddServerDialog dialog(this, servers_);

   int result = dialog.exec();
   if (result == QDialog::Rejected)
      return;

   dirty_ = true;

   std::string serverName = dialog.getServerName().toStdString();
   std::string serverUrl = dialog.getServerUrl().toStdString();
   bool allowPathMapping = dialog.getAllowPathMapping();
   std::vector<SessionServerPathMapping> mappings = dialog.getPathMappings();

   bool isDefault = ui->serversList->count() == 0;
   boost::shared_ptr<SessionServer> pServer = boost::make_shared<SessionServer>(serverName,
                                                                                serverUrl,
                                                                                isDefault,
                                                                                allowPathMapping,
                                                                                mappings);
   servers_.push_back(pServer);
   insertServerItem(pServer);
}

void SessionServerSettingsDialog::modifyServer()
{
   int row = ui->serversList->currentRow();
   if (row < 0)
      return;

   boost::shared_ptr<SessionServer> pServer = servers_.at(row);
   SessionServerSettingsAddServerDialog dialog(this,
                                               servers_,
                                               QString::fromStdString(pServer->name()),
                                               QString::fromStdString(pServer->url()),
                                               pServer->allowPathMapping(),
                                               pServer->pathMappings());

   int result = dialog.exec();
   if (result == QDialog::Rejected)
      return;

   dirty_ = true;

   std::string serverName = dialog.getServerName().toStdString();
   std::string serverUrl = dialog.getServerUrl().toStdString();
   bool allowPathMapping = dialog.getAllowPathMapping();
   std::vector<SessionServerPathMapping> mappings = dialog.getPathMappings();

   pServer->setName(serverName);
   pServer->setUrl(serverUrl);
   pServer->setAllowPathMapping(allowPathMapping);
   pServer->setPathMappings(mappings);

   ui->serversList->currentItem()->setText(labelFromServerItem(pServer));
}

QString SessionServerSettingsDialog::labelFromServerItem(const boost::shared_ptr<SessionServer>& pItem)
{
   QString label;
   if (pItem->isDefault())
   {
      label += QString::fromUtf8("[Default] ");
   }

   label += QString::fromStdString(pItem->label());
   return label;
}

void SessionServerSettingsDialog::insertServerItem(const boost::shared_ptr<SessionServer>& pItem)
{
   ui->serversList->addItem(labelFromServerItem(pItem));
   if (pItem->isDefault())
      updateDefaultServer(pItem);
}

void SessionServerSettingsDialog::serverSelectionChanged(int index)
{
   bool enabled = index >= 0;
   bool isAdminConfig = sessionServerSettings().configSource() == ConfigSource::Admin;

   ui->modifyButton->setEnabled(enabled && !isAdminConfig);
   ui->removeButton->setEnabled(enabled && !isAdminConfig);

   // test button is usable even when in admin config mode
   ui->testButton->setEnabled(enabled);

   // do not allow the user to use the set default button on the existing default
   bool selectedItemIsDefault = (index >= 0 && servers_.at(index)->isDefault());
   ui->setDefaultButton->setEnabled(enabled &&
                                    !selectedItemIsDefault &&
                                    !isAdminConfig);
}

void SessionServerSettingsDialog::removeServer()
{
   int selectedIndex = ui->serversList->currentRow();
   if (selectedIndex >= 0)
   {
      dirty_ = true;

      ui->serversList->takeItem(selectedIndex);
      bool removedItemIsDefault = servers_.at(selectedIndex)->isDefault();
      servers_.erase(servers_.begin() + selectedIndex);

      if (removedItemIsDefault && servers_.size() > 0)
      {
         pDefaultServer_.reset();

         if (servers_.size() > 0)
            updateDefaultServer(servers_.at(0));
      }

      if (servers_.size() > 0)
      {
         // do not allow the user to use the set default button on the existing default
         bool selectedItemIsDefault = (selectedIndex >= 0 && servers_.at(ui->serversList->currentRow())->isDefault());
         ui->setDefaultButton->setEnabled(!selectedItemIsDefault);
      }
   }
}

void SessionServerSettingsDialog::setDefaultServer()
{
   int index = ui->serversList->currentRow();
   if (index < 0)
      return;

   dirty_ = true;

   boost::shared_ptr<SessionServer> newDefaultServer = servers_.at(index);
   updateDefaultServer(newDefaultServer);

   // now that we've updated the default server, disable the set default button
   // so the user cannot attempt to set default on the default
   ui->setDefaultButton->setEnabled(false);
}

void SessionServerSettingsDialog::updateDefaultServer(const boost::shared_ptr<SessionServer>& pNewDefault)
{
   if (pDefaultServer_)
   {
      pDefaultServer_->setIsDefault(false);
      updateItemLabel(pDefaultServer_);
   }

   pNewDefault->setIsDefault(true);
   pDefaultServer_ = pNewDefault;
   updateItemLabel(pDefaultServer_);
}

void SessionServerSettingsDialog::updateItemLabel(const boost::shared_ptr<SessionServer>& pItem)
{
   auto iter = std::find(servers_.begin(), servers_.end(), pItem);
   if (iter == servers_.end())
      return;

   int index = iter - servers_.begin();
   ui->serversList->item(index)->setText(labelFromServerItem(pItem));
}

void SessionServerSettingsDialog::testServer()
{
   int index = ui->serversList->currentRow();
   if (index < 0)
      return;

   boost::shared_ptr<SessionServer> server = servers_.at(index);
   Error error = server->test();
   if (error)
   {
      LOG_ERROR(error);
      showInvalidServerError(error);
      return;
   }

   showValidServerMessage();
}

void SessionServerSettingsDialog::accept()
{
   // only save settings when not in admin config mode
   if (sessionServerSettings().configSource() == ConfigSource::Admin)
   {
      QDialog::accept();
      return;
   }

   SessionLocation location = SessionLocation::Ask;
   switch (ui->startNewSessionsCombo->currentIndex())
   {
      case 0:
         location = SessionLocation::Ask;
         break;
      case 1:
         location = SessionLocation::Locally;
         break;
      case 2:
         location = SessionLocation::Server;
         break;
   }

   CloseServerSessions closeOnExit = CloseServerSessions::Never;
   switch (ui->closeRemoteSessionsCombo->currentIndex())
   {
      case 0:
         closeOnExit = CloseServerSessions::Ask;
         break;
      case 1:
         closeOnExit = CloseServerSessions::Always;
         break;
      case 2:
         closeOnExit = CloseServerSessions::Never;
         break;
   }

   std::vector<SessionServer> sessionServers;
   for (const boost::shared_ptr<SessionServer>& server : servers_)
      sessionServers.push_back(*server);

   sessionServerSettings().save(sessionServers, location, closeOnExit);

   QDialog::accept();
}

void SessionServerSettingsDialog::reject()
{
   if (showCancelMessage())
      QDialog::reject();
}

void SessionServerSettingsDialog::showInvalidServerError(const Error& error)
{
   showError(this,
             QString::fromUtf8("Invalid Session Server"),
             QString::fromStdString(error.getProperty("description")),
             QString());
}

void SessionServerSettingsDialog::showValidServerMessage()
{
   showInfo(this,
            QString::fromUtf8("Session Server Connected"),
            QString::fromUtf8("Successfully connected to session server"),
            QString());
}

bool SessionServerSettingsDialog::showCancelMessage()
{
   if (dirty_)
   {
      return showYesNoDialog(
               QMessageBox::Information,
               this,
               QStringLiteral("Discard Changes"),
               QStringLiteral("Do you wish to close the settings dialog and discard unsaved changes?"),
               QStringLiteral(),
               false);
   }
   else
   {
      return true;
   }
}

} // desktop
} // rstudio
