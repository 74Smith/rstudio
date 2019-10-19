/*
 * DesktopWinOptionsPro.cpp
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

#include "DesktopWinOptionsPro.hpp"

#include <core/Log.hpp>
#include <core/system/RegistryKey.hpp>

#include <shared_core/Error.hpp>

namespace rstudio {
namespace desktop {

void readLicenseRegistry(std::string* pLicenseProxy, std::string* pLicenseServer)
{
   core::system::RegistryKey regKey;
   core::Error error = regKey.open(HKEY_LOCAL_MACHINE,
                             "Software\\RStudio\\licensing",
                             KEY_READ);
   if (error)
   {
      if (error != systemError(boost::system::errc::no_such_file_or_directory, core::ErrorLocation()))
      {
         LOG_ERROR(error);
      }
      return;
   }

   std::string licenseProxy = regKey.getStringValue("license-proxy", "");
   std::string licenseServer = regKey.getStringValue("license-server", "");

   if (!licenseProxy.empty())
      *pLicenseProxy = licenseProxy;
   if (!licenseServer.empty())
      *pLicenseServer = licenseServer;
}

} // namespace desktop
} // namespace rstudio
