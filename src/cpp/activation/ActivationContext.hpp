/*
 * ActivationContext.hpp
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

#ifndef RSTUDIO_ACTIVATION_CONTEXT_HPP
#define RSTUDIO_ACTIVATION_CONTEXT_HPP

#include <iostream>
#include <string>
#include <shared_core/json/Json.hpp>
#include <core/activation/LicenseError.hpp>

#include "ActivationSystem.hpp"

namespace rstudio {
namespace activation {

// ActivationContext 
// -----------------
// Abstract class representing a product activation system; implemented by a local activator (using
// TurboActivate) and a remote activator (using TurboFloat), as well as independent file-based
// activator. Should not reference TA_* or TF_* APIs or constants. 
class ActivationContext : public boost::noncopyable 
{
public:
   virtual ~ActivationContext();

   // load licensing data from a PDets file (this process is largely identical
   // on TurboActivate and TurboFloat)
   virtual bool loadData(const core::FilePath& dataDir);

   // factory method: create context appropriate to license management command
   static boost::shared_ptr<ActivationContext> createContext(
         const std::string& command);

   // pure virtual methods ----------------------------------------------------
   virtual void setProxy(const std::string& proxy) = 0;
   virtual int dispatchCommand(const std::string& command, 
         const std::string& argument) = 0;

protected: 
   // return handle used to refer to product 
   uint32_t handle();

   // Report an intermediate or non-fatal error. Message is written to stderr (if it's a terminal)
   // otherwise via LOG_*.
   void reportError(const std::string& action, HRESULT hr) const;

   void reportError(const std::string& action,
                    core::activation::LicError licError,
                    const std::string& message) const;

   // The error that is reported by a failed license-manager command.
   void reportFailed(const std::string& action, HRESULT hr) const;

   void reportFailed(const std::string& action,
                    core::activation::LicError licError,
                    const std::string& message) const;

   std::string getLicenseField(const std::string& name,
                               const std::string& defaultValue = std::string());
   double expirationTimeFromField();
   bool verifyArgumentProvided(const std::string& name,
         const std::string& command, const std::string& arg);
   void updateVerifyConfig(bool offline);
   void printLicenseFields();
   int computeDaysLeft();
   void reportProxyError(const std::string& proxy, core::activation::LicenseError err);

   // status reporting
   std::string computeActivatedStatus(bool toLower = false);
   void reportActivatedStatus(bool sign, bool connectivityIssue = false);
   void reportEvaluationStatus(bool sign, bool connectivityIssue = false);

   core::json::Object buildActivatedStatus();
   core::json::Object buildEvaluationStatus();

   // manipulate custom licensing fields 
   template <typename T>
   void printField(const std::string& name, const T& value)
   {
      std::cout << name << ": " << value << std::endl;
   }
   void maybePrintLicenseField(const std::string& name);
   void maybeAddLicenseField(const std::string& name, 
         core::json::Object* pStatusJson);

   // pure virtual methods ----------------------------------------------------
   virtual uint32_t obtainHandle() = 0;
   virtual HRESULT pdetsFromPath(const char* path) = 0;
   virtual HRESULT getFeatureValue(const PLATFORM_CHAR* name,
                                   PLATFORM_CHAR* buffer,
                                   int bufSize) = 0;
   virtual core::activation::LicenseError getLicenseError(HRESULT status) const = 0;
   virtual std::string getProductKey() = 0;
   virtual bool hasProductKey() = 0;
   virtual HRESULT trialDays(uint32_t* pDaysRemaining) = 0;
   virtual std::string trialType() = 0;
   virtual bool hasTrial() = 0;
   virtual double expirationTime() = 0;
   virtual std::string licenseEngineVersion() = 0;

private:
   uint32_t handle_ = 0;
};

} // namespace rstudio
} // namespace activation

#endif

