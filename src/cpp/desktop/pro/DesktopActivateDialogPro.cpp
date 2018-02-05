/*
 * DesktopActivateDialogPro.cpp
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

#include "DesktopActivateDialogPro.hpp"
#include "ui_DesktopActivateDialogPro.h"

namespace rstudio {
namespace desktop {

void showActivateDialog(QWidget* pParent)
{
   DesktopActivateDialogPro dialog(pParent);
   dialog.exec();
}

DesktopActivateDialogPro::DesktopActivateDialogPro(QWidget *parent) :
   QDialog(parent),
   ui(new Ui::DesktopActivateDialogPro)
{
   ui->setupUi(this);
}

DesktopActivateDialogPro::~DesktopActivateDialogPro()
{
   delete ui;
}

} // desktop
} // rstudio
