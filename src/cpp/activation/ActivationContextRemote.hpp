/*
 * ActivationContextRemote.hpp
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

#ifndef RSTUDIO_ACTIVATION_CONTEXT_REMOTE_HPP
#define RSTUDIO_ACTIVATION_CONTEXT_REMOTE_HPP

#include "ActivationContext.hpp"

#include <boost/function.hpp>
#include <boost/asio/io_service.hpp>
#include <boost/asio/signal_set.hpp>
#include <boost/asio/deadline_timer.hpp>
#include <iostream>

namespace rstudio {
namespace activation {

// ActivationContextRemote
// -----------------------
// Implementation of ActivationContext using TurboFloat to activate the
// product using a floating license obtained via a lease from a licensing
// server.
class ActivationContextRemote : public ActivationContext
{
public:
   ActivationContextRemote();
   ~ActivationContextRemote() override;
   int saveServer(const std::string& address);
   void setProxy(const std::string& proxy) override;
   int acquireLease(unsigned retrySeconds, bool verbose);
   int dispatchCommand(const std::string& command, const std::string& argument) override;
   bool hasSavedServer();

   static const char* s_supportedCommands[];
   
   // lease callbacks
   void leaseCallback(uint32_t status);

private:
   void signalHandler(const boost::system::error_code error, int signal);
   void notifyExpired(core::activation::LicError resultCode);
   void notifyActivated();
   void retryLeaseAcquisition(const boost::system::error_code& error);
   void setRetryTimer(bool reset);
   std::string getSavedServer();
   int status();
   void reportStatus();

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

   // members
   bool haveLease_;
   unsigned retrySeconds_;
   unsigned retries_;
   boost::asio::io_service service_;
   boost::asio::deadline_timer timer_;
   bool verbose_ = false;
};

} // namespace rstudio
} // namespace activation

#endif

