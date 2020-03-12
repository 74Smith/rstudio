/*
 * ActivationContextLocal.hpp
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

#ifndef RSTUDIO_ACTIVATION_CONTEXT_LOCAL_HPP
#define RSTUDIO_ACTIVATION_CONTEXT_LOCAL_HPP

#include "ActivationContext.hpp"

#include <boost/function.hpp>
#include <iostream>

namespace rstudio {
namespace activation {

// ActivationContextLocal
// ----------------------
// Implementation of ActivationContext using TurboActivate to activate the
// product locally; supports verified and unverified trials as well as both
// online and offline activation.
class ActivationContextLocal : public ActivationContext
{
public:
   ActivationContextLocal();
   ~ActivationContextLocal() override;
   void setProxy(const std::string& proxy) override;
   int initialize();
   int verify(bool sign);
   int extendEvaluation(const std::string& key, bool offline);
   int extendEvaluationRequest();
   int beginEvaluationRequest();
   int beginEvaluationOffline(const std::string& type, const std::string& file);
   int activate(const std::string& key);
   int activateOfflineRequest(const std::string& key);
   int activateOffline(const std::string& file);
   int deactivate();
   int deactivateOffline();
   int status();
   int dispatchCommand(const std::string& command, const std::string& argument) override;

   static const char* s_supportedCommands[];
   
private:
   bool isActivated(HRESULT* pHR = nullptr);
   bool isGenuine(HRESULT* pHR = nullptr);
   bool prepareForActivation(const std::string& key,
                             boost::function<int()> alreadyActivatedFunction,
                             int* pExitStatus);
   int generateOfflineRequest(
         const std::string& type,
         boost::function<HRESULT(const PLATFORM_CHAR*)> generator);
   int offlineAlreadyActivated();
   void printInternetWarning(std::ostream& os);
   bool hasProductKey() override;
   void setTrialDaysRemaining(uint32_t days);
   void updateTrialDaysRemaining();
   HRESULT trialDaysRemaining(uint32_t* pDaysRemaining);
   HRESULT trialDaysRemaining(bool retry, uint32_t* pDaysRemaining);
   HRESULT beginTrial();

   // implement required methods from ActivationContext 
   uint32_t obtainHandle() override;
   HRESULT pdetsFromPath(const char* path) override;
   core::activation::LicenseError getLicenseError(HRESULT status) const override;
   HRESULT getFeatureValue(const PLATFORM_CHAR* name,
                           PLATFORM_CHAR* buffer,
                           int bufSize) override;
   std::string getProductKey() override;
   HRESULT trialDays(uint32_t* pDaysRemaining) override;
   std::string trialType() override;
   bool hasTrial() override;
   double expirationTime() override;
   std::string licenseEngineVersion() override;

   uint32_t trialFlags_;
};

} // namespace rstudio
} // namespace activation

#endif

