/*
 * DialogExtendTrialDialogPro.cpp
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

#include "DesktopExtendTrialDialogPro.hpp"
#include "ui_DesktopExtendTrialDialogPro.h"

namespace rstudio {
namespace desktop {

ExtendTrialDialog::ExtendTrialDialog(
      QWidget *parent,
      std::function<void()> onSet,
      std::function<void()> onError,
      std::function<void()> onCancel) :
   QDialog(parent),
   ui(new Ui::ExtendTrialDialog),
   onSet_(onSet),
   onError_(onError),
   onCancel_(onCancel)
{
   ui->setupUi(this);
   setWindowModality(Qt::WindowModal);
}

ExtendTrialDialog::~ExtendTrialDialog()
{
   delete ui;
}

void ExtendTrialDialog::accept()
{
   QDialog::accept();
   onSet_();
}

void ExtendTrialDialog::reject()
{
   QDialog::reject();
   onCancel_();
}

} // desktop
} // rstudio
