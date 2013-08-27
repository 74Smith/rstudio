/*
 * ActivationCommands.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "ActivationCommands.hpp"

#include <iostream>

#include <boost/format.hpp>

#include <core/Error.hpp>

#include <core/system/PosixSystem.hpp>

#include <limelm/TurboActivate.h>

// TODO: version guid needs to be configured in
// TODO: offline variations of commands
// TODO: review all messages / user experience
// TODO: headless version of status called from app
// TODO: verify that everything works with only root initialize all in setup

#define RSERVER_VERSION_GUID "11b943ce5216847a17f3f3.96903836"

using namespace core ;

namespace activation {

namespace {

std::string errorMessage(HRESULT status)
{
   switch(status)
   {
      case TA_FAIL:
         return "Licensing operation failed.";

      case TA_E_PKEY:
         return "Invalid product key.";

      case TA_E_ACTIVATE:
         return "The product needs to be activated.";

      case TA_E_INET:
         return "Connection to the server failed.";

      case TA_E_INUSE:
         return "The product key has already been activated with "
                "the maximum number of computers.";

      case TA_E_REVOKED:
         return "The product key has been revoked.";

      case TA_E_GUID:
         return "The version GUID doesn't match that of the product "
                "details file.";

      case TA_E_PDETS:
         return "The product details file \"TurboActivate.dat\" "
                "failed to load.";

      case TA_E_TRIAL:
         return "The trial data has been corrupted, using the oldest "
                "date possible.";

      case TA_E_TRIAL_EUSED:
         return "The trial extension has already been used.";

      case TA_E_TRIAL_EEXP:
         return "The activation or trial extension has expired.";

      case TA_E_REACTIVATE:
         return "The product key needs to be reactivated because your "
                "hardware has changed or the features data has changed.";

      case TA_E_COM:
         return "The hardware id couldn't be generated due to an error "
                "in the COM setup.";

      case TA_E_INSUFFICIENT_BUFFER:
         return "The buffer size was too small. Create a larger buffer "
                "and try again.";

      case TA_E_PERMISSION:
         return "Insufficient system permission. Try again with sudo or "
                "as the root user";

      case TA_E_INVALID_FLAGS:
         return "Flags passed to a licensing function were invalid or missing.";

      case TA_E_IN_VM:
         return "The licensing command failed because this program "
                "if running inside a virtual machine / hypervisor.";

      case TA_E_EDATA_LONG:
         return "The \"extra data\" was too long. You're limited to 255 "
                "UTF-8 characters.";

      case TA_E_INVALID_ARGS:
         return "The arguments passed to the function are invalid.";

      case TA_E_KEY_FOR_TURBOFLOAT:
         return "The product key used is for TurboFloat, not TurboActivate.";

      case TA_E_INET_DELAYED:
         return "TA_E_INET error previously, waiting 5 hours before "
                "rechecking on the network.";

      case TA_E_FEATURES_CHANGED:
         return "Features changed after reactivation";

      case TA_E_ANDROID_NOT_INIT:
         return "Failed to call the TA_InitAndroid() function before using "
                "the TurboActivate functions.";

      default:
         return "Unknown error occurred.";
   }
}

int reportError(const std::string& action, HRESULT hr)
{
   boost::format fmt ("Error %1%: (%2%): %3%");
   std::string msg = boost::str(fmt % action % hr % errorMessage(hr));
   if (core::system::stderrIsTerminal())
   {
      std::cerr << msg << std::endl;
   }
   else
   {
      LOG_ERROR_MESSAGE(msg);
   }
   return EXIT_FAILURE;
}


// read the current product key (returns <unknown> if it can't be ascertained)
std::string getProductKey()
{
   std::string key;
   int pkeySize = ::GetPKey(NULL, 0);
   std::vector<char> pkeyBuffer(pkeySize);
   HRESULT hr = ::GetPKey(&(pkeyBuffer[0]), pkeyBuffer.size());
   if (hr == TA_OK)
   {
      std::copy(pkeyBuffer.begin(),
                pkeyBuffer.end(),
                std::back_inserter(key));
   }
   else
   {
      key = "<unknown>";
      reportError("reading product key", hr);
   }

   return key;
}

// quick offline check for activation status
bool isActivated()
{
   return ::IsActivated(RSERVER_VERSION_GUID) == TA_OK;
}

std::string getLicenseField(const std::string& name,
                            const std::string& defaultValue = std::string())
{
   int bufferSize = ::GetFeatureValue(name.c_str(), NULL, 0);
   std::vector<char> buffer(bufferSize);
   HRESULT hr = ::GetFeatureValue(name.c_str(), &(buffer[0]), buffer.size());
   if (hr == TA_OK)
   {
      return std::string(buffer.begin(), buffer.end());
   }
   else
   {
      reportError("reading license field '" + name + "'", hr);
      return defaultValue;
   }
}


} // anonymous namespace


void setProxy(const std::string& proxy)
{
   HRESULT hr = ::SetCustomProxy(proxy.c_str());
   if (hr != TA_OK)
   {
      std::cerr << "Error setting proxy to " << proxy
                << std::endl << std::endl;
      std::cerr << "Proxy should be specified in the form: "
                << "http://username:password@host:port/"
                << std::endl << std::endl
                << "Example 1 (just a host): http://127.0.0.1/"
                << std::endl
                << "Example 2 (host and port): http://127.0.0.1:8080/"
                << std::endl
                << "Example 3 (all 3): http://user:pass@127.0.0.1:8080/"
                << std::endl << std::endl
                << "If the port is not specified it will default to 1080"
                << std::endl;
   }
}

int initialize()
{
   if (core::system::effectiveUserIsRoot())
   {
      HRESULT hr = ::UseTrial(TA_SYSTEM);
      if (hr != TA_OK)
         return reportError("initializing license manager", hr);
      else
         return EXIT_SUCCESS;
   }
   else
   {
      std::cerr << "root privillege is required to initialize "
                << "the license manager" << std::endl;
      return EXIT_FAILURE;
   }
}

int status()
{
   // call IsGenuine so that we always interact with the license server
   HRESULT hr = ::IsGenuine(RSERVER_VERSION_GUID);
   if (hr == TA_OK || hr == TA_E_FEATURES_CHANGED)
   {
      // print activation status
      std::cerr << "Product is activated (Product key: " << getProductKey()
                << ")" << std::endl;

      // print expiration date
      std::cerr << "License expires at " <<
                   getLicenseField("expiration", "<unknown>") << std::endl;

   }
   else
   {
      // print the activation status
      if (hr == TA_E_ACTIVATE)
      {
         std::cerr << "The product is not currently activated" << std::endl;
      }
      else
      {
         std::cerr << errorMessage(hr) << std::endl;
      }

      // check for a trial
      uint32_t daysRemaining = 0;
      hr = ::TrialDaysRemaining(RSERVER_VERSION_GUID, &daysRemaining);
      if (hr != TA_OK)
      {
         std::cerr << "Error checking trial days remaining ("
                   << errorMessage(hr) << ")" << std::endl;
      }
      else
      {
         if (daysRemaining > 0)
         {
            std::cerr << "Product trial in progress (" << daysRemaining
                      << " days remaining)" << std::endl;
         }
         else
         {
            std::cerr << "The product trial window has expired" << std::endl;
         }
      }

   }

   return EXIT_SUCCESS;
}

int activate(const std::string& key)
{ 
   // check if we are already activated
   if (isActivated())
   {
      std::cerr << "Error: Already activated (Product key: " << getProductKey()
                << ")" << std::endl << "You can use the license-manager "
                << "deactivate command to remove the activation" << std::endl;
      return EXIT_FAILURE;
   }

   // verify and store key
   HRESULT hr = ::CheckAndSavePKey(key.c_str(), TA_SYSTEM);
   if (hr != TA_OK)
      return reportError("validating product key", hr);

   // perform the activation
   hr = ::Activate();
   if (hr != TA_OK)
      return reportError("activating product key", hr);

   return EXIT_SUCCESS;
}

int activateOffline(const std::string& key)
{

   return EXIT_SUCCESS;
}

int deactivate()
{
   if (!isActivated())
   {
      std::cerr << "Error: Product is not currently activated" << std::endl;
      return EXIT_FAILURE;
   }

   HRESULT hr = ::Deactivate(1);
   if (hr != TA_OK)
      return reportError("deactivating product key", hr);

   return EXIT_SUCCESS;
}

int deactivateOffline()
{
   return EXIT_SUCCESS;
}

int extendEvaluation(const std::string& key)
{
   HRESULT hr = ::ExtendTrial(key.c_str());
   if (hr == TA_OK)
   {
      std::cerr << "Evaluation period sucessfully extended" << std::endl;
      return status();
   }
   else
   {
      reportError("attempting to extend evaluation", hr);
      return EXIT_FAILURE;
   }
}

int extendEvaluationOffline(const std::string& key)
{
   return EXIT_SUCCESS;
}


} // namespace activation
