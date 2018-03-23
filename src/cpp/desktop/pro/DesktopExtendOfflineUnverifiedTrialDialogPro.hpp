/*
 * DesktopExtendOfflineUnverifiedTrialDialogPro.hpp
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

#ifndef DESKTOP_EXTEND_UNVERIFIED_TRIAL_DIALOG_PRO_HPP
#define DESKTOP_EXTEND_UNVERIFIED_TRIAL_DIALOG_PRO_HPP

#include <QDialog>
#include <functional>

namespace Ui {
class ExtendOfflineUnverifiedTrialDialog;
}

namespace rstudio {
namespace desktop {

class ExtendOfflineUnverifiedTrialDialog : public QDialog
{
   Q_OBJECT

public:
   ExtendOfflineUnverifiedTrialDialog(
         QWidget *parent,
         std::function<void()> onExtended,
         std::function<void()> onError,
         std::function<void()> onCancel);

   ~ExtendOfflineUnverifiedTrialDialog() override;

public Q_SLOTS:
   void accept() override;
   void reject() override;
   void textEdited(const QString& text);

Q_SIGNALS:

private:
   Ui::ExtendOfflineUnverifiedTrialDialog *ui;
   std::function<void()> onExtended_;
   std::function<void()> onError_;
   std::function<void()> onCancel_;
};

} // desktop
} // rstudio

#endif // DESKTOP_EXTEND_UNVERIFIED_TRIAL_DIALOG_PRO_HPP
