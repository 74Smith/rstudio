/*
 * DesktopActivateTrialDialog:wPro.hpp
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
#ifndef DESKTOP_ACTIVATE_TRIAL_DIALOG_PRO_HPP
#define DESKTOP_ACTIVATE_TRIAL_DIALOG_PRO_HPP

#include <QDialog>
#include <functional>

namespace Ui {
class ActivateTrialDialog;
}

namespace rstudio {
namespace desktop {

class ActivateTrialDialog : public QDialog
{
   Q_OBJECT

public:
   ActivateTrialDialog(
         QWidget *parent,
         std::function<void()> onActivated,
         std::function<void()> onError,
         std::function<void()> onCancel);

   ~ActivateTrialDialog() override;

public Q_SLOTS:
   void reject() override;
   void generate();
   void activate();

Q_SIGNALS:

private:
   void save(const QString& requestText);

private:
   Ui::ActivateTrialDialog *ui;
   std::function<void()> onActivated_;
   std::function<void()> onError_;
   std::function<void()> onCancel_;
};

} // desktop
} // rstudio

#endif // DESKTOP_ACTIVATE_TRIAL_DIALOG_PRO_HPP
