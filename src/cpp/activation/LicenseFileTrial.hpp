/*
 * LicenseFileTrial.hpp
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

#ifndef RSTUDIO_LICENSE_FILE_TRIAL_HPP
#define RSTUDIO_LICENSE_FILE_TRIAL_HPP

#define LICENSE_TYPE_TRIAL "trial"

#include "LicenseFile.hpp"

namespace rstudio {
namespace activation {

// LicenseFileTrial
// ----------------
// Represents a trial license file. Trial licenses aren't backed by LimeLM keys
// and don't contain any license fields.
class LicenseFileTrial: public LicenseFile
{
public:
   HRESULT loadLicenseData(const core::json::Object& data) override;
   std::string featureValue(const std::string& feature) override;
   LicenseType licenseType() override;

private:
   std::string signatureText() override;
};

} // namespace rstudio
} // namespace activation

#endif
