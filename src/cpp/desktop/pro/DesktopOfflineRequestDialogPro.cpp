/*
 * DesktopOfflineRequestDialogPro.cpp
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

#include "DesktopOfflineRequestDialogPro.hpp"
#include "ui_DesktopOfflineRequestDialogPro.h"

#include <QPushButton>

namespace rstudio {
namespace desktop {

OfflineRequestDialog::OfflineRequestDialog(
      QWidget *parent,
      const QString& request) :
   QDialog(parent),
   ui(new Ui::OfflineRequestDialog)
{
   ui->setupUi(this);
   setWindowModality(Qt::WindowModal);

   QPushButton* pCopy = new QPushButton(tr("Copy to clipboard"));
   pCopy->setAutoDefault(false);
   ui->buttonBox->addButton(pCopy, QDialogButtonBox::ActionRole);
   connect(pCopy, &QPushButton::clicked,
           this, &OfflineRequestDialog::copy);

   ui->requestTextEdit->setPlainText(request);
   ui->requestTextEdit->selectAll();
}

OfflineRequestDialog::~OfflineRequestDialog()
{
   delete ui;
}

void OfflineRequestDialog::copy()
{
   ui->requestTextEdit->selectAll();
   ui->requestTextEdit->copy();
}

} // desktop
} // rstudio
