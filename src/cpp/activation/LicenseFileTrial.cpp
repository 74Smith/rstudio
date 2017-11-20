/*
 * LicenseFileTrial.cpp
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

#include "ActivationContextFile.hpp"
#include "LicenseFileTrial.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace activation {

std::string LicenseFileTrial::signatureText()
{
   return productGuid() + "trial" + licensee() + expirationString() + 
      issueCode();
}

LicenseType LicenseFileTrial::licenseType()
{
   return LicenseType::LicenseTypeTrial;
}

HRESULT LicenseFileTrial::loadLicenseData(const json::Object& data)
{
   // read shared licensing data
   HRESULT hr = LicenseFile::loadLicenseData(data);
   if (hr != LF_OK)
   {
      return hr;
   }

   return LF_OK;
}

std::string LicenseFileTrial::featureValue(const std::string& feature)
{
   // trials have no features
   return "";
}

} // namespace rstudio
} // namespace activation
