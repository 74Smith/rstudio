/*
 * DesktopSessionLaunchLocationDialogPro.hpp
 *
 * Copyright (C) 2019 by RStudio, Inc.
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

#ifndef DESKTOP_SESSION_LAUNCH_LOCATION_DIALOG_PRO_HPP
#define DESKTOP_SESSION_LAUNCH_LOCATION_DIALOG_PRO_HPP

#include <boost/optional.hpp>

#include <QDialog>
#include <functional>

#include "DesktopSessionServersOverlay.hpp"

namespace Ui {
class SessionLaunchLocationDialog;
}

namespace rstudio {
namespace desktop {

class SessionLaunchLocationDialog : public QDialog
{
   Q_OBJECT

public:
   SessionLaunchLocationDialog(QWidget* parent = nullptr);
   ~SessionLaunchLocationDialog() override;

   boost::optional<SessionServer> getSessionServer();

public Q_SLOTS:
   void accept() override;
   void reject() override;

private:
   void populateSettings();

   void sessionRadioButtonToggled(bool enabled);
   void modifySettings();

   Ui::SessionLaunchLocationDialog *ui;
};

} // desktop
} // rstudio

#endif // DESKTOP_SESSION_LAUNCH_LOCATION_DIALOG_PRO_HPP

