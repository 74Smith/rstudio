/*
 * DesktopOfflineDeactivationDialogPro.hpp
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

#ifndef DESKTOP_OFFLINE_DEACTIVATION_DIALOG_PRO_HPP
#define DESKTOP_OFFLINE_DEACTIVATION_DIALOG_PRO_HPP

#include <QDialog>
#include <functional>
#include <shared_core/FilePath.hpp>

namespace Ui {
class OfflineDeactivationDialog;
}

namespace rstudio {
namespace desktop {

class OfflineDeactivationDialog : public QDialog
{
   Q_OBJECT

public:
   OfflineDeactivationDialog(
         QWidget *parent,
         std::function<void(const core::FilePath& deactivationFile)> onDeactivated,
         std::function<void()> onError,
         std::function<void()> onCancel);

   ~OfflineDeactivationDialog() override;

public Q_SLOTS:
   void reject() override;
   void deactivate();

Q_SIGNALS:

private:
   core::FilePath save(const QString& requestText);

private:
   Ui::OfflineDeactivationDialog *ui;
   std::function<void(const core::FilePath&)> onDeactivated_;
   std::function<void()> onError_;
   std::function<void()> onCancel_;
};

} // desktop
} // rstudio

#endif // DESKTOP_OFFLINE_DEACTIVATION_DIALOG_PRO_HPP

