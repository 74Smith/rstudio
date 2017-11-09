/*
 * LicenseFile.hpp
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

#ifndef RSTUDIO_LICENSE_FILE_HPP
#define RSTUDIO_LICENSE_FILE_HPP

#include <core/FilePath.hpp>
#include <map>
#include <boost/date_time/posix_time/posix_time.hpp>

#define LICENSE_HEADER "-----BEGIN RSTUDIO LICENSE-----"
#define LICENSE_FOOTER "-----END RSTUDIO LICENSE-----"

namespace rstudio {
namespace activation {

// LicenseFile
// -----------
// Encapsulates validation and parsing of license files.
class LicenseFile
{
public:
   HRESULT loadLicenseFile(const core::FilePath& file);
   HRESULT isGenuine();

   // accessors
   std::string productName();
   std::string productGuid();
   std::string issueCode();
   std::string productKey();
   std::string featureValue(const std::string& feature);
   boost::posix_time::ptime issueDate();
   std::string licensee();

private:
   std::string productName_;
   std::string productGuid_;
   std::string issueCode_;
   std::string productKey_;
   std::map<std::string, std::string> fields_;
   boost::posix_time::ptime issueDate_;
   std::string licensee_;
   std::string signature_;
};

} // namespace rstudio
} // namespace activation

#endif
