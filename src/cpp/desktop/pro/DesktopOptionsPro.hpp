/*
 * DesktopOptionsPro.hpp
 *
 * Copyright (C) 2009-18 by RStudio, PBC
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

#ifndef DESKTOP_OPTIONS_PRO_HPP
#define DESKTOP_OPTIONS_PRO_HPP

#include <boost/noncopyable.hpp>
#include <boost/optional.hpp>
#include <boost/date_time.hpp>

#include <QSettings>

#include <core/activation/LicenseManager.hpp>
#include <core/ProgramStatus.hpp>

#if defined(__APPLE__)
#define FORMAT QSettings::NativeFormat
#else
#define FORMAT QSettings::IniFormat
#endif

namespace rstudio {
namespace desktop {

class OptionsPro;
OptionsPro& optionsPro();

// OptionsPro handles Pro-specific desktop settings.
//
// Settings may come from a config file in /etc/rstudio/rdesktop.conf (Posix) or
// %programdata%\RStudio\RDesktop.conf (Windows). If present, these have priority and
// are read-only for normal users. Typical use would be for admin to push these files
// to systems to preconfigure things for end-users.
//
// Otherwise, settings are stored via the Qt settings API, and may be modified by users.
// These are in  ~/.config/RStudio/desktopPro.ini (Linux), the macOS defaults system under
// the com.rstudio.desktopPro domain, or %appdata%\RStudio\desktopPro.ini  for Windows.
//
// Some settings are stored externally via license-manager (e.g. license server), and this
// class is only used to see if there's a config-file entry for it.
//
// Note that desktop also has separate open-source settings, see DesktopOptions.hpp.
//
class OptionsPro : boost::noncopyable
{
public:
   core::ProgramStatus read(const QStringList& arguments);

   void setLicenseProxy(const std::string& proxy);
   std::string getLicenseProxy() const;
   bool adminLicenseProxy() const; // did value come from admin config file?

   // not persisted, no default: only returns a value if specified in conf file or command-line
   boost::optional<std::string> getLicenseServer() const;

   // not persisted, default true: only changed with conf file or command-line
   bool getAutodetectLicenseServer() const;

   // not persisted: only changed with conf file or command-line
   std::string getSessionServer() const;
   std::string getSessionUrl() const;
   boost::posix_time::time_duration getLauncherServerAuthRefreshSeconds() const;
   boost::posix_time::time_duration getSessionServerConnectionTimeoutSeconds() const;
   bool verifySslCerts() const;

   // not persisted, must be invoked by command-line
   bool useTempCookies() const;

private:
   OptionsPro() : settings_(
                     FORMAT, QSettings::UserScope,
                     QString::fromUtf8("RStudio"),
                     QString::fromUtf8("desktopPro"))
   {
   }
   friend OptionsPro& optionsPro();

   // User read/write settings
   QSettings settings_;

   // general settings
   bool runDiagnostics_ = false;

   // Settings from conf file (if present, overrides the QSettings)
   boost::optional<std::string> licenseProxy_;
   boost::optional<std::string> licenseServer_;
   bool autoDetectLicenseServer_ = true;
   std::string sessionServer_;
   std::string sessionUrl_;
   int launcherServerAuthRefreshSeconds_;
   int sessionServerConnectionTimeoutSeconds_;
   bool verifySslCerts_ = true;
   bool useTempCookies_ = false;
};

} // namespace desktop
} // namespace rstudio

#endif // DESKTOP_OPTIONS_PRO_HPP

