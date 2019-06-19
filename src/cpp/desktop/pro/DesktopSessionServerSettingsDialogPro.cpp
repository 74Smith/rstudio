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

namespace rstudio {
namespace desktop {

SessionServerSettingsDialog::SessionServerSettingsDialog() :
   QDialog(nullptr),
   ui(new Ui::SessionServerSettingsDialog)
{
   ui->setupUi(this);

   setWindowIcon(QIcon(QString::fromUtf8(":/icons/RStudio.ico")));
   setWindowFlags((windowFlags() | Qt::Dialog | Qt::MSWindowsFixedSizeDialogHint) & ~Qt::WindowContextHelpButtonHint);
   setWindowModality(Qt::WindowModal);

   ui->modifyButton->setEnabled(false);
   ui->removeButton->setEnabled(false);
   ui->setDefaultButton->setEnabled(false);
   ui->testButton->setEnabled(false);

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
   connect(ui->closeRemoteSessionsCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
           this, &SessionServerSettingsDialog::serverSelectionChanged);
}

SessionServerSettingsDialog::~SessionServerSettingsDialog()
{
   delete ui;
}

void SessionServerSettingsDialog::addServer()
{
   SessionServerSettingsAddServerDialog dialog;
   dialog.exec();
}

void SessionServerSettingsDialog::modifyServer()
{

}

void SessionServerSettingsDialog::removeServer()
{
   int selectedIndex = ui->closeRemoteSessionsCombo->currentIndex();
   if (selectedIndex >= 0)
   {
      ui->closeRemoteSessionsCombo->removeItem(selectedIndex);
   }
}

void SessionServerSettingsDialog::setDefaultServer()
{

}

void SessionServerSettingsDialog::testServer()
{

}

void SessionServerSettingsDialog::serverSelectionChanged(int index)
{

}

void SessionServerSettingsDialog::save()
{
}

void SessionServerSettingsDialog::reject()
{
   QDialog::reject();
}

} // desktop
} // rstudio
