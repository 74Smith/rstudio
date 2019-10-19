/*
 * LicenseFile.hpp
 *
 * Copyright (C) 2009-19 by RStudio, Inc.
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

#ifndef RSTUDIO_LICENSE_FILE_HPP
#define RSTUDIO_LICENSE_FILE_HPP

#include <map>
#include <string>

#include <shared_core/FilePath.hpp>
#include <shared_core/json/Json.hpp>

#include <boost/date_time/posix_time/posix_time.hpp>

#define LICENSE_HEADER "-----BEGIN RSTUDIO LICENSE-----"
#define LICENSE_FOOTER "-----END RSTUDIO LICENSE-----"

namespace rstudio {
namespace activation {

enum class LicenseType
{
   LicenseTypeTrial,
   LicenseTypeFull
};

// LicenseFile
// -----------
// Encapsulates validation and parsing of license files. This is a base class
// which can represent either a full license with a key (LicenseFileKey) or a
// trial license (LicenseFileTrial).
class LicenseFile
{
public:
   virtual ~LicenseFile() = default;

   // factory for producing appropriate license file class from file
   static HRESULT loadLicenseFile(const core::FilePath& file, 
         boost::shared_ptr<LicenseFile>* pFile);
   HRESULT isGenuine();

   // virtuals for implementation by specific license file types
   virtual HRESULT loadLicenseData(const core::json::Object& data);
   virtual std::string featureValue(const std::string& feature) = 0;
   virtual LicenseType licenseType() = 0;

   // accessors
   std::string productName();
   std::string productGuid();
   std::string issueCode();
   boost::posix_time::ptime issueDate();
   boost::posix_time::ptime expirationDate();
   std::string licensee();
   std::string feature(const std::string& feature);

protected:
   virtual std::string signatureText() = 0;
   std::string expirationString();

private:
   std::string productName_;
   std::string productGuid_;
   std::string issueCode_;
   boost::posix_time::ptime issueDate_;
   boost::posix_time::ptime expirationDate_;
   std::string expirationString_;
   std::string licensee_;
   std::string signature_;
};

} // namespace rstudio
} // namespace activation

#endif
