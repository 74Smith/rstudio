/*
 * LicenseFileKey.hpp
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

#ifndef RSTUDIO_LICENSE_FILE_KEY_HPP
#define RSTUDIO_LICENSE_FILE_KEY_HPP

#include "LicenseFile.hpp"

#define LICENSE_TYPE_KEY "key"

namespace rstudio {
namespace activation {

// LicenseFileKey
// --------------
// Represents a license file backed by a LimeLM product key. These license
// files include all the license fields that LimeLM does.
class LicenseFileKey: public LicenseFile
{
public:
   HRESULT loadLicenseData(const core::json::Object& data) override;
   std::string featureValue(const std::string& feature) override;
   LicenseType licenseType() override;
   std::string productKey();

private:
   std::string signatureText() override;

   std::string productKey_;
   std::string createdDate_;
   std::string customerEmail_;
   std::map<std::string, std::string> fields_;
};

} // namespace rstudio
} // namespace activation

#endif
