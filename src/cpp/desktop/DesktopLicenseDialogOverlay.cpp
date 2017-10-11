/*
 * DesktopLicenseDialogOverlay.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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

#include "DesktopLicenseDialogOverlay.hpp"

#include <QMessageBox>
#include <QPushButton>

#include "DesktopActivationOverlay.hpp"
#include "DesktopUtils.hpp"

namespace rstudio {
namespace desktop {
namespace activation {

void showLicenseDialog()
{
   // TODO (gary) replace this placeholder with real licensing dialog
   std::string message = rstudio::desktop::activation::activation().licenseStateMessage();
   QMessageBox errorMsg(safeMessageBoxIcon(QMessageBox::Information),
                        QString::fromUtf8("RStudio Pro"),
                        QString::fromUtf8(message.c_str()));
   errorMsg.addButton(new QPushButton(QString::fromUtf8("OK")),
                      QMessageBox::AcceptRole);
   errorMsg.exec();
}

} // namespace activation
} // namespace desktop
} // namespace rstudio
