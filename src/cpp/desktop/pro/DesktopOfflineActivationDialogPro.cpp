/*
 * DesktopOfflineActivationDialogPro.cpp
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

#include "DesktopOfflineActivationDialogPro.hpp"
#include "ui_DesktopOfflineActivationDialogPro.h"

namespace rstudio {
namespace desktop {

OfflineActivationDialog::OfflineActivationDialog(QWidget *parent, const QString& key) :
   QDialog(parent),
   ui(new Ui::OfflineActivationDialog)
{
   Q_UNUSED(key); // TODO (gary) seed license key field with this
   ui->setupUi(this);
   setWindowModality(Qt::WindowModal);
}

OfflineActivationDialog::~OfflineActivationDialog()
{
   delete ui;
}

} // desktop
} // rstudio

