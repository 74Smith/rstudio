/*
 * DesktopExtendTrialDialogPro.hpp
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

#ifndef DESKTOP_EXTEND_TRIAL_DIALOG_PRO_HPP
#define DESKTOP_EXTEND_TRIAL_DIALOG_PRO_HPP

#include <QDialog>

namespace Ui {
class DesktopExtendTrialDialogPro;
}

namespace rstudio {
namespace desktop {

void showExtendTrialDialog(QWidget* pParent);

class DesktopExtendTrialDialogPro : public QDialog
{
   Q_OBJECT

public:
   explicit DesktopExtendTrialDialogPro(QWidget *parent = 0);
   ~DesktopExtendTrialDialogPro();

private:
   Ui::DesktopExtendTrialDialogPro *ui;
};

} // desktop
} // rstudio

#endif // DESKTOP_EXTEND_TRIAL_DIALOG_PRO_HPP
