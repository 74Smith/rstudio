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

#include <core/FileSerializer.hpp>
#include "DesktopUtils.hpp"
#include "DesktopActivationOverlay.hpp"

namespace rstudio {
namespace desktop {

SessionServerSettingsDialog::SessionServerSettingsDialog() :
   QDialog(nullptr),
   ui(new Ui::SessionServerSettingsDialog)
{
   ui->setupUi(this);

   setWindowIcon(QIcon(QString::fromUtf8(":/icons/RStudio.ico")));
   setWindowFlags((windowFlags() | Qt::Dialog) & ~Qt::WindowContextHelpButtonHint);
   setWindowModality(Qt::WindowModal);
}

SessionServerSettingsDialog::~SessionServerSettingsDialog()
{
   delete ui;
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
