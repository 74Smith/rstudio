/*
 * DesktopActivateTrialDialogPro.cpp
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

#include "DesktopActivateTrialDialogPro.hpp"
#include "ui_DesktopActivateTrialDialogPro.h"

namespace rstudio {
namespace desktop {

ActivateTrialDialog::ActivateTrialDialog(
      QWidget *parent,
      std::function<void()> onActivated,
      std::function<void()> onError,
      std::function<void()> onCancel) :
   QDialog(parent),
   ui(new Ui::ActivateTrialDialog),
   onActivated_(onActivated),
   onError_(onError),
   onCancel_(onCancel)
{
   ui->setupUi(this);
}

ActivateTrialDialog::~ActivateTrialDialog()
{
   delete ui;
}

} // desktop
} // rstudio
