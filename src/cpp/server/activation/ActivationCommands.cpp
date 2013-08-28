/*
 * ActivationCommands.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "ActivationCommands.hpp"

#include <cstdio>

#include <iostream>

#include <boost/format.hpp>

#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/StringUtils.hpp>
#include <core/FileSerializer.hpp>

#include <core/system/PosixSystem.hpp>

#include <limelm/TurboActivate.h>

#include "ActivationOptions.hpp"

#include "limelm-config.h"



// TODO: add license-manager evaluate (or activate) calls to ec2

// TODO: headless version of status called from app (option for proxy)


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
         return "Licensing failed because this program "
                "is running inside a virtual machine. "
                "Please contact RStudio customer support to arrange for "
                "activation on this virtual machine.";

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
                pkeyBuffer.end()-1,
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
   return ::IsActivated(LIMELM_VERSION_GUID) == TA_OK;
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
   else if (hr == TA_FAIL)
   {
      return defaultValue;
   }
   else
   {
      reportError("reading license field '" + name + "'", hr);
      return defaultValue;
   }
}

int generateOfflineRequest(const std::string& type,
                           boost::function<HRESULT(STRCTYPE)> generator)
{
   // create a temporary file for the deactivation request
   FilePath tempFilePath(std::tmpnam(NULL));

   // perform the request
   HRESULT hr = generator(tempFilePath.absolutePath().c_str());
   if (hr != TA_OK)
   {
      reportError("generating offline " + type + " request", hr);
      return EXIT_FAILURE;
   }

   // read the file back in
   std::string requestFile;
   Error error = core::readStringFromFile(tempFilePath, &requestFile);
   if (error)
   {
      std::cerr << "Error reading offline " + type + " request ("
                << error.summary() << ")" << std::endl;
      return EXIT_FAILURE;
   }

   // write it to stdout
   std::cout << std::endl << requestFile << std::endl << std::endl;

   return EXIT_SUCCESS;
}

uint32_t activationContext()
{
   return activation::options().userOnly() ? TA_USER : TA_SYSTEM;
}

bool prepareForActivation(const std::string& key,
                          boost::function<int()> alreadyActivatedFunction,
                          int* pExitStatus)
{
   // check if we are already activated
   if (isActivated())
   {
      std::string currentKey = getProductKey();
      if (currentKey == key)
      {
         *pExitStatus = alreadyActivatedFunction();
         return false;
      }
      else
      {
         std::cerr << "Error: Already activated with another key ("
                << getProductKey() << ")" << std::endl
                << "You can use the license-manager deactivate command "
                << "to remove the existing activation" << std::endl;
         *pExitStatus = EXIT_FAILURE;
         return false;
      }
   }

   // verify and store key
   HRESULT hr = ::CheckAndSavePKey(key.c_str(), activationContext());
   if (hr != TA_OK)
   {
      *pExitStatus = reportError("validating product key", hr);
      return false;
   }
   else
   {
      *pExitStatus = EXIT_SUCCESS; // not used since we return true
      return true;
   }
}

uint32_t trialDaysRemaining()
{
   uint32_t daysRemaining = 0;
   HRESULT hr = ::TrialDaysRemaining(LIMELM_VERSION_GUID, &daysRemaining);
   if (hr != TA_OK)
   {
      std::cerr << "Error checking trial days remaining ("
                << errorMessage(hr) << ")" << std::endl;
   }
   return daysRemaining;
}

template <typename T>
void printField(const std::string& name, const T& value)
{
   std::cerr << name << ": " << value << std::endl;
}

void maybePrintLicenseField(const std::string& name)
{
   std::string value = getLicenseField(string_utils::toLower(name));
   if (!value.empty())
      printField(name, value);
}

void reportActivatedStatus()
{
   std::cerr << std::endl;
   printField("Status", "Activated");
   printField("Product-Key", getProductKey());
   maybePrintLicenseField("Edition");
   maybePrintLicenseField("Cores");
   maybePrintLicenseField("Connections");
   maybePrintLicenseField("Custom1");
   maybePrintLicenseField("Custom2");
   maybePrintLicenseField("Custom3");
   printField("Expires", getLicenseField("expiration", "<unknown>"));
   std::cerr << std::endl;
}

int offlineAlreadyActivated()
{
   reportActivatedStatus();
   return EXIT_SUCCESS;
}

void reportEvaluationStatus()
{
   uint32_t daysRemaining = trialDaysRemaining();

   std::cerr << std::endl;
   if (daysRemaining > 0)
   {
      printField("Status", "Evaluation");
      printField("Days-Left", daysRemaining);
   }
   else
   {
      printField("Status", "Expired");
   }
   std::cerr << std::endl;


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
   uint32_t context = activationContext();

   if ((context == TA_SYSTEM) && !core::system::effectiveUserIsRoot())
   {
      std::cerr << "root privillege is required to initalize "
                << "the license manager" << std::endl;
      return EXIT_FAILURE;
   }

   // call check and save product key with an invalid key to
   // initialize the activation context (so subsequent calls
   // don't require root). This will be an error but will still
   // initialize the context correctly
   ::CheckAndSavePKey(NULL, context);

   // initialize trial context
   HRESULT hr = ::UseTrial(context);
   if (hr != TA_OK)
      return reportError("initializing license manager", hr);
   else
      return EXIT_SUCCESS;
}

int status()
{
   // call IsGenuine so that we always interact with the license server
   HRESULT hr = ::IsGenuine(LIMELM_VERSION_GUID);
   if (hr == TA_OK || hr == TA_E_FEATURES_CHANGED)
   {
      reportActivatedStatus();
   }
   else
   {
      // show errors that aren't lack of activation
      if (hr != TA_E_ACTIVATE)
      {
         std::cerr << errorMessage(hr) << std::endl;
      }

      reportEvaluationStatus();
   }

   return EXIT_SUCCESS;
}


int extendEvaluation(const std::string& key)
{
   HRESULT hr = ::ExtendTrial(key.c_str());
   if (hr == TA_OK)
   {
      // show online status (calls back to activation serveR)
      if (key.length() <= 34)
      {
         return status();
      }
      // show offline status (local data access only)
      else
      {
         if (isActivated())
            reportActivatedStatus();
         else
            reportEvaluationStatus();
      }

      return EXIT_SUCCESS;
   }
   else
   {
      reportError("attempting to extend evaluation", hr);
      return EXIT_FAILURE;
   }
}


int activate(const std::string& key)
{ 
   int exitStatus;
   if (!prepareForActivation(key, status, &exitStatus))
      return exitStatus;

   // perform the activation
   HRESULT hr = ::Activate();
   if (hr != TA_OK)
      return reportError("activating product key", hr);

   return status();
}

int activateOfflineRequest(const std::string& key)
{
   int exitStatus;
   if (!prepareForActivation(key, offlineAlreadyActivated, &exitStatus))
      return exitStatus;

   return generateOfflineRequest("activation", ::ActivationRequestToFile);
}

int activateOffline(const std::string& file)
{
   if (!FilePath(file).exists())
   {
      std::cerr << "The specified offline activation file (" << file
                << ") does not exist." << std::endl;
      return EXIT_FAILURE;
   }

   HRESULT hr = ::ActivateFromFile(file.c_str());
   if (hr != TA_OK)
      return reportError("performing offline activation", hr);

   reportActivatedStatus();

   return EXIT_SUCCESS;
}

int deactivate()
{
   if (!isActivated())
      return status();

   HRESULT hr = ::Deactivate(1);
   if (hr != TA_OK)
      return reportError("deactivating product key", hr);

   return status();
}

int deactivateOffline()
{
   return generateOfflineRequest("deactivation",
                                 boost::bind(DeactivationRequestToFile, _1, 1));
}


} // namespace activation
