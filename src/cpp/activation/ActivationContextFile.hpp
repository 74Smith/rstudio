/*
 * ActivationContextFile.hpp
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

#ifndef RSTUDIO_ACTIVATION_CONTEXT_FILE_HPP
#define RSTUDIO_ACTIVATION_CONTEXT_FILE_HPP

#include "ActivationContext.hpp"
#include "LicenseFile.hpp"

#include <shared_core/FilePath.hpp>
#include <boost/function.hpp>
#include <iostream>

#define LICENSE_FILE_EXT ".lic"

// Success/failure (for symmetry with LimeLM APIs)
#define LF_OK   ((HRESULT)0L)
#define LF_FAIL ((HRESULT)1L)

// Individual error codes
#define LF_E_OPEN         ((HRESULT)0x00000002L)  // license file can't be opened
#define LF_E_PARSE        ((HRESULT)0x00000003L)  // license file can't be parsed
#define LF_E_EXPIRED      ((HRESULT)0x00000004L)  // license is expired
#define LF_E_PRODUCT      ((HRESULT)0x00000005L)  // license is for wrong product
#define LF_E_FIELDS       ((HRESULT)0x00000006L)  // license fields are incorrect
#define LF_E_DATES        ((HRESULT)0x00000007L)  // license dates not recognized
#define LF_E_NOT_LICENSE  ((HRESULT)0x00000008L)  // not actually a license file
#define LF_E_HMAC         ((HRESULT)0x00000009L)  // couldn't compute hmac signature
#define LF_E_SIGNATURE    ((HRESULT)0x0000000AL)  // incorrect signature
#define LF_E_DECODE       ((HRESULT)0x0000000BL)  // base64 license data invalid
#define LF_E_DECRYPT      ((HRESULT)0x0000000CL)  // aes decryption failed
#define LF_E_LENGTH       ((HRESULT)0x0000000DL)  // not enough bytes in license file
#define LF_E_LICENSE_TYPE ((HRESULT)0x0000000EL)  // unknown license type
#define LF_E_ACTIVATED    ((HRESULT)0x0000000FL)  // file already activated

namespace rstudio {
namespace activation {

// ActivationContextFile
// ---------------------
// Implementation of ActivationContext using an ordinary file.
class ActivationContextFile : public ActivationContext
{
public:
   ActivationContextFile();
   ~ActivationContextFile() override;

   static core::FilePath locateLicenseFile(const core::FilePath& dataDir);
   static const char* s_supportedCommands[];

   bool loadData(const core::FilePath& licenseFile) override;
   int dispatchCommand(const std::string& command, const std::string& argument) override;
   void setProxy(const std::string& proxy) override;
   
private:
   static core::FilePath findLicenseFile(const core::FilePath& searchDir);
   int status();
   int activate();
   int deactivate();
   int verify();
   int acquireLease(bool verbose);
   int activateFile(const std::string& path);
   HRESULT licenseStatus();
   int reportStatus();

   // implement required methods from ActivationContext 
   uint32_t obtainHandle() override;
   HRESULT pdetsFromPath(const char* path) override;
   core::activation::LicenseError getLicenseError(HRESULT status) const override;
   HRESULT getFeatureValue(const PLATFORM_CHAR* name,
                           PLATFORM_CHAR* buffer,
                           int bufSize) override;
   std::string getProductKey() override;
   bool hasProductKey() override;
   HRESULT trialDays(uint32_t* pDaysRemaining) override;
   std::string trialType() override;
   bool hasTrial() override;
   double expirationTime() override;
   std::string licenseEngineVersion() override;

   boost::shared_ptr<LicenseFile> pLicenseData_;
   HRESULT loadStatus_;
   core::FilePath licenseFile_;
};

} // namespace rstudio
} // namespace activation

#endif

