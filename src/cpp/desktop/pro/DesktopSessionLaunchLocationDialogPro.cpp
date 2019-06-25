/*
 * DesktopSessionLaunchLocationDialogPro.cpp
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

#include "DesktopSessionLaunchLocationDialogPro.hpp"
#include "ui_DesktopSessionLaunchLocationDialogPro.h"

#include <QPushButton>

#include "DesktopUtils.hpp"

#include "pro/DesktopSessionServerSettingsDialogPro.hpp"

namespace rstudio {
namespace desktop {

SessionLaunchLocationDialog::SessionLaunchLocationDialog(
   QWidget* parent) :
      QDialog(parent),
      ui(new Ui::SessionLaunchLocationDialog)
{
   ui->setupUi(this);

   setWindowIcon(QIcon(QString::fromUtf8(":/icons/RStudio.ico")));
   setWindowFlags((windowFlags() | Qt::Dialog | Qt::MSWindowsFixedSizeDialogHint) & ~Qt::WindowContextHelpButtonHint);
   setWindowModality(Qt::WindowModal);

   connect(ui->radioServer, &QRadioButton::toggled,
           this, &SessionLaunchLocationDialog::sessionRadioButtonToggled);
   connect(ui->buttonSettings, &QPushButton::clicked,
           this, &SessionLaunchLocationDialog::modifySettings);

   populateSettings();
}

SessionLaunchLocationDialog::~SessionLaunchLocationDialog()
{
   delete ui;
}

void SessionLaunchLocationDialog::populateSettings()
{
   // populate the server list
   ui->comboBoxServers->clear();
   for (const SessionServer& server : sessionServerSettings().servers())
   {
      QString label = QString::fromStdString(server.getName().empty() ?
                                                server.getUrl() :
                                                server.getName());
      ui->comboBoxServers->addItem(label);
   }

   if (sessionServerSettings().servers().size() > 0)
   {
      // we have servers so ensure the radio button is selectable
      ui->radioServer->setEnabled(true);

      // select the default server
      auto iter = std::find_if(sessionServerSettings().servers().begin(),
                               sessionServerSettings().servers().end(),
                               [](const SessionServer& item) { return item.isDefault(); });
      int index = 0;
      if (iter != sessionServerSettings().servers().end())
         index = iter - sessionServerSettings().servers().begin();

      ui->comboBoxServers->setCurrentIndex(index);
   }
   else
   {
      // no servers - gray out radio button
      ui->radioServer->setEnabled(false);

      // forecefully select local launch
      ui->radioLocally->setChecked(true);
   }
}

void SessionLaunchLocationDialog::sessionRadioButtonToggled(bool enabled)
{
   ui->comboBoxServers->setEnabled(enabled);
}

void SessionLaunchLocationDialog::modifySettings()
{
   SessionServerSettingsDialog dialog(this);
   int result = dialog.exec();
   if (result == QDialog::Accepted)
      populateSettings();
}

boost::optional<SessionServer> SessionLaunchLocationDialog::getSessionServer()
{
   if (ui->radioLocally->isChecked())
      return boost::optional<SessionServer>();
   else
      return boost::optional<SessionServer>(sessionServerSettings().servers()
                                            .at(ui->comboBoxServers->currentIndex()));
}

void SessionLaunchLocationDialog::accept()
{
   QDialog::accept();
}

void SessionLaunchLocationDialog::reject()
{
   QDialog::reject();
}

} // desktop
} // rstudio
