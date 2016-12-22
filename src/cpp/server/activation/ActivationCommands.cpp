/*
 * ActivationCommands.cpp
 *
 * Copyright (C) 2009-16 by RStudio, Inc.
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

#include "ActivationCommands.hpp"

#include <cstdio>

#include <iostream>

#include <boost/format.hpp>
#include <boost/scope_exit.hpp>

#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/StringUtils.hpp>
#include <core/DateTime.hpp>
#include <core/FileSerializer.hpp>

#include <core/system/PosixSystem.hpp>

#include <core/http/Util.hpp>

#include <core/json/Json.hpp>

#include <limelm/TurboActivate.h>
#include <limelm/TurboFloat.h>

#include "ActivationOptions.hpp"
#include "ActivationMessage.hpp"
#include "ActivationVerifyConfig.hpp"

#include "limelm-config.h"

using namespace rstudio::core ;

namespace rstudio {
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

      case TA_E_PDETS:
         return "The product details file \"TurboActivate.dat\" "
                "failed to load.";

      case TA_E_TRIAL:
         return "The trial data has been corrupted, using the oldest "
                "date possible.";

      case TA_E_TRIAL_EUSED:
         return "The trial extension has already been used.";

      case TA_E_EXPIRED: // same as TA_E_TRIAL_EEXP
         return "The activation has expired or the system time has been "
                "tampered with. Ensure your time, timezone, and date "
                "settings are correct.";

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

      case TA_E_IN_SANDBOX:
         return "The function failed because this instance of your program "
                "is running inside a Sandbox (e.g. Sandboxie, Docker, etc.) "
                "and you've prevented the function from running inside a "
                "Sandbox";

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

      case TA_E_NO_MORE_DEACTIVATIONS:
         return "This product key had a limited number of allowed deactivations. "
                "No more deactivations are allowed for the product key. This product "
                "is still activated on this computer.";

      case TA_E_ACCOUNT_CANCELED:
         return "Can't activate because the LimeLM account is cancelled.";

      case TA_E_ALREADY_ACTIVATED:
         return "You can't use a product key because your app is already "
                "activated with a product key. To use a new product key, first "
                "deactivate using either the TA_Deactivate() or "
                "TA_DeactivationRequestToFile().";

      case TA_E_INVALID_HANDLE:
         return "The handle is not valid. To get a handle use TA_GetHandle().";

      case TA_E_ENABLE_NETWORK_ADAPTERS:
         return "There are network adapters on the system that are disabled "
                "and TurboActivate couldn't read their hardware properties "
                "(even after trying and failing to enable the adapters "
                "automatically). Enable the network adapters, re-run the "
                "function, and TurboActivate will be able to remember the "
                "adapters even if the adapters are disabled in the future.";

      case TA_E_ALREADY_VERIFIED_TRIAL:
         return "The trial is already a verified trial. You need to use the "
                "TA_VERIFIED_TRIAL flag. Can't downgrade a verified trial to "
                "an unverified trial.";

      case TA_E_TRIAL_EXPIRED:
         return "The verified trial has expired. You must request a trial "
                "extension from RStudio customer support.";

      case TA_E_MUST_SPECIFY_TRIAL_TYPE: 
         return "You must specify the trial type (TA_UNVERIFIED_TRIAL or "
                "TA_VERIFIED_TRIAL).  And you can't use both flags. Choose one "
                "or the other. We recommend TA_VERIFIED_TRIAL.";

      case TA_E_MUST_USE_TRIAL:
         return "You must call TA_UseTrial() before you can get the number of "
                "trial days remaining.";

      case TA_E_NO_MORE_TRIALS_ALLOWED:
         return "In the LimeLM account either the trial days is set to 0, OR "
                "the account is set to not auto-upgrade and thus no more "
                "verified trials can be made.";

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

// return the handle identifying the product to TurboActivate 
uint32_t taHandle()
{
   static uint32_t handle = 0;
   if (handle == 0)
   {
      // we haven't obtained the handle yet; attempt to do so
      handle = ::TA_GetHandle(LIMELM_VERSION_GUID);
   }
   if (handle == 0)
   {
      // if we still don't have a handle, emit an error
      reportError("obtaining handle", TA_E_INVALID_HANDLE);
   }
   return handle;
}

// set or return the trial flags
uint32_t trialFlags(uint32_t newFlags = 0)
{
   static uint32_t flags = TA_VERIFIED_TRIAL;
   if (newFlags != 0)
      flags = newFlags;
   return flags;
}

// read the current product key (returns <unknown> if it can't be ascertained)
std::string getProductKey()
{
   std::string key;
   int pkeySize = ::TA_GetPKey(taHandle(), NULL, 0);
   std::vector<char> pkeyBuffer(pkeySize);
   HRESULT hr = ::TA_GetPKey(taHandle(), &(pkeyBuffer[0]), pkeyBuffer.size());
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
bool isActivated(HRESULT* pHR = NULL)
{
   HRESULT hr;
   if (pHR == NULL)
      pHR = &hr;

   *pHR = ::TA_IsActivated(taHandle());
   return *pHR == TA_OK;
}

bool isGenuine(HRESULT* pHR = NULL)
{
   HRESULT hr;
   if (pHR == NULL)
      pHR = &hr;

   *pHR = ::TA_IsGenuine(taHandle());
   return (*pHR == TA_OK || *pHR == TA_E_FEATURES_CHANGED);
}

std::string getLicenseField(const std::string& name,
                            const std::string& defaultValue = std::string())
{
   int bufferSize = ::TA_GetFeatureValue(taHandle(), name.c_str(), NULL, 0);
   std::vector<char> buffer(bufferSize);
   HRESULT hr = ::TA_GetFeatureValue(taHandle(), name.c_str(), 
         &(buffer[0]), buffer.size());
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
   // create a temporary file for the request
   FilePath tempFilePath;
   Error error = FilePath::tempFilePath(&tempFilePath);
   if (error)
   {
      std::cerr << "Error generating temporary file " + error.summary()
                << std::endl;
   }

   // remove on exit
   BOOST_SCOPE_EXIT( (&tempFilePath) )
   {
      Error error = tempFilePath.remove();
      if (error)
         LOG_ERROR(error);
   }
   BOOST_SCOPE_EXIT_END

   // perform the request
   HRESULT hr = generator(tempFilePath.absolutePath().c_str());
   if (hr != TA_OK)
   {
      reportError("generating offline " + type + " request", hr);
      return EXIT_FAILURE;
   }

   // read the file back in
   std::string requestFile;
   error = core::readStringFromFile(tempFilePath, &requestFile);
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
   return TA_SYSTEM;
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
   HRESULT hr = ::TA_CheckAndSavePKey(taHandle(), key.c_str(), 
                                      activationContext());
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
   HRESULT hr = ::TA_TrialDaysRemaining(taHandle(), trialFlags(), 
         &daysRemaining);
   if (hr != TA_OK)
   {
      std::cerr << "Error checking trial days remaining ("
                << errorMessage(hr) << ")" << std::endl;
   }
   return daysRemaining;
}

double expirationTime()
{
   std::string expiration = getLicenseField("expiration");
   if (!expiration.empty())
   {
      using namespace boost::posix_time;
      time_input_facet dateFacet(1);
      dateFacet.format("%Y-%m-%d %H:%M:%S");
      std::stringstream dateStream;
      dateStream.str(expiration);
      dateStream.imbue(std::locale(dateStream.getloc(), &dateFacet));
      ptime expirationDateTime(not_a_date_time);
      dateStream >> expirationDateTime ;

      if (expirationDateTime.is_not_a_date_time())
         return 0;
      else
         return date_time::millisecondsSinceEpoch(expirationDateTime);
   }
   else
   {
      return 0;
   }
}

template <typename T>
void printField(const std::string& name, const T& value)
{
   std::cout << name << ": " << value << std::endl;
}

void maybePrintLicenseField(const std::string& name)
{
   std::string value = getLicenseField(string_utils::toLower(name));
   if (!value.empty())
      printField(name, value);
}

void maybeAddLicenseField(const std::string& name, json::Object* pStatusJson)
{
   std::string value = getLicenseField(string_utils::toLower(name));
   if (!value.empty())
      (*pStatusJson)[name] = value;
}

// determine whether "activated" is actually expired based on
// the current expiration date
std::string computeActivatedStatus(bool toLower = false)
{
   std::string status;

   if (expirationTime() < date_time::millisecondsSinceEpoch())
      status = "Expired";
   else
      status = "Activated";

   if (toLower)
      status = string_utils::toLower(status);

   return status;
}


void reportActivatedStatus()
{
   if (options().quiet())
      return;

   std::cout << std::endl;
   printField("Status", computeActivatedStatus());
   printField("Product-Key", getProductKey());
   maybePrintLicenseField("Edition");
   maybePrintLicenseField("Cores");
   maybePrintLicenseField("Connections");
   maybePrintLicenseField("Custom1");
   maybePrintLicenseField("Custom2");
   maybePrintLicenseField("Custom3");
   maybePrintLicenseField("Users");
   maybePrintLicenseField("Shiny-Users");
   printField("Expiration", getLicenseField("expiration"));
   std::cout << std::endl;
}

int offlineAlreadyActivated()
{
   reportActivatedStatus();
   return EXIT_SUCCESS;
}

void reportEvaluationStatus()
{
   if (options().quiet())
      return;

   uint32_t daysRemaining = trialDaysRemaining();

   std::cout << std::endl;
   if (daysRemaining > 0)
   {
      printField("Status", "Evaluation");
      printField("Days-Left", daysRemaining);
   }
   else
   {
      printField("Status", "Expired");
   }
   std::cout << std::endl;
}

json::Object buildActivatedStatus()
{
   json::Object statusJson;
   statusJson["status"] = computeActivatedStatus(true);
   maybeAddLicenseField("edition", &statusJson);
   maybeAddLicenseField("cores", &statusJson);
   maybeAddLicenseField("connections", &statusJson);
   maybeAddLicenseField("custom1", &statusJson);
   maybeAddLicenseField("custom2", &statusJson);
   maybeAddLicenseField("custom3", &statusJson);
   maybeAddLicenseField("users", &statusJson);
   maybeAddLicenseField("shiny-users", &statusJson);
   statusJson["expiration"] = expirationTime();
   return statusJson;
}

json::Object buildEvaluationStatus()
{
   json::Object statusJson;
   uint32_t daysRemaining = trialDaysRemaining();

   if (daysRemaining > 0)
   {
      statusJson["status"] = "evaluation";
      statusJson["days-left"] = static_cast<int>(daysRemaining);
   }
   else
   {
      statusJson["status"] = "expired";
   }

   return statusJson;
}

void printInternetWarning(std::ostream& os)
{
   os << "The product is activated however the license manager "
      << "is currently unable to connect to the license server "
      << "to verify the activation." << std::endl << std::endl;

   os << " Please ensure that you can make a connection to the activation "
      << "server and then re-activate the product." << std::endl << std::endl;

   os << " If internet connections are permanently unavailable on this system "
      << "you should re-activate using an offline activation (see the "
      << "License Management chapter of the server Admin Guide for details "
      << "on offline activation)."
      << std::endl << std::endl;
}

} // anonymous namespace


bool loadData(const core::FilePath& dataDir)
{
   std::string path = dataDir.childPath("license-manager.conf").absolutePath();
   HRESULT hr = ::TA_PDetsFromPath(path.c_str());
   if (hr != TA_OK)
   {
      reportError("loading data", hr);
      return false;
   }
   else
   {
      return true;
   }
}

void setProxy(const std::string& proxy)
{
   HRESULT hr = ::TA_SetCustomProxy(proxy.c_str());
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
   // determine activation context
   uint32_t context = activationContext();

   // call check and save product key with an invalid key to initialize the
   // activation context (so subsequent calls don't require root). This will be
   // an error but will still initialize the context correctly
   ::TA_CheckAndSavePKey(taHandle(), NULL, context);

   // initialize trial context; try for a verified trial
   HRESULT hr = ::TA_UseTrial(taHandle(), 
                              activationContext() | trialFlags(), 
                              NULL);

   // if we failed due to network connectivity, fall back to an unverified 
   // trial (note that this will fail if we a verified trial was established
   // at some point in the past)
   if (hr == TA_E_INET) 
   {
      hr = ::TA_UseTrial(taHandle(),
                         activationContext() | trialFlags(TA_UNVERIFIED_TRIAL), 
                         NULL);
   }

   if (hr != TA_OK)
      return reportError("initializing license manager", hr);
   else
      return EXIT_SUCCESS;
}

int verify()
{
   // set proxy if necessary
   std::string proxy = verifyConfig().proxy();
   if (!proxy.empty())
      activation::setProxy(proxy);

   // do verification (skip inet errors if offline)
   GENUINE_OPTIONS options;
   options.nLength = sizeof(GENUINE_OPTIONS);
   options.flags = TA_SKIP_OFFLINE;
   options.nDaysBetweenChecks = 90;
   options.nGraceDaysOnInetErr = 14;
   HRESULT hr = ::TA_IsGenuineEx(taHandle(), &options);

   // build json status to return
   json::Object statusJson;
   if (hr == TA_OK || hr == TA_E_FEATURES_CHANGED ||
       hr == TA_E_INET || hr == TA_E_INET_DELAYED)
   {
      if (hr == TA_E_INET || hr == TA_E_INET_DELAYED)
         printInternetWarning(std::cerr);

      statusJson = buildActivatedStatus();
   }
   else
   {
      // There is still activation data on the computer and it's valid.
      // This means that IsGenuineEx() is saying "not activated"
      // (a.k.a. TA_FAIL) because the customer blocked connections to the
      // activation servers (intentionally or not) for nDaysBetweenChecks +
      // nGraceDaysOnInetErr days. In this case we call IsGenuine directly
      // to ensure that we connect to the internet (just calling
      // IsGenuineEx isn't enough because it waits 5 hours after a failure
      // to actually call the server back again)
      if (isActivated() && isGenuine(&hr))
      {
         statusJson = buildActivatedStatus();
      }
      else
      {
         // if we are activated but can't connect to reverify let the user know
         if (isActivated())
             printInternetWarning(std::cerr);

         // log errors that aren't lack of activation
         if (hr != TA_E_ACTIVATE && hr != TA_FAIL)
            std::cerr << errorMessage(hr) << std::endl;

         statusJson = buildEvaluationStatus();
      }
   }

   // add timestamp
   statusJson["ts"] = date_time::millisecondsSinceEpoch();

   // serialize the json into a message
   std::ostringstream ostr;
   json::write(statusJson, ostr);
   std::string message = ostr.str();

   // get the message signature
   std::string signature;
   Error error = activation::sig(message, &signature);
   if (error)
   {
      std::cerr << "Licensing error: " + error.summary() << std::endl;
      return EXIT_FAILURE;
   }

   // write the message signature and message
   std::cout << signature << std::endl;
   std::cout << message << std::endl;
   return EXIT_SUCCESS;
}

int status()
{ 
   // check status (skip inet errors if offline)
   GENUINE_OPTIONS options;
   options.nLength = sizeof(GENUINE_OPTIONS);
   options.flags = TA_SKIP_OFFLINE;
   options.nDaysBetweenChecks = 90;
   options.nGraceDaysOnInetErr = 14;
   HRESULT hr = ::TA_IsGenuineEx(taHandle(), &options);

   // report as necessary
   if (hr == TA_OK || hr == TA_E_FEATURES_CHANGED ||
       hr == TA_E_INET || hr == TA_E_INET_DELAYED)
   {
      if (hr == TA_E_INET || hr == TA_E_INET_DELAYED)
         printInternetWarning(std::cerr);

      reportActivatedStatus();
   }
   else
   {
      // There is still activation data on the computer and it's valid.
      // This means that IsGenuineEx() is saying "not activated"
      // (a.k.a. TA_FAIL) because the customer blocked connections to the
      // activation servers (intentionally or not) for nDaysBetweenChecks +
      // nGraceDaysOnInetErr days. In this case we call IsGenuine directly
      // to ensure that we connect to the internet (just calling
      // IsGenuineEx isn't enough because it waits 5 hours after a failure
      // to actually call the server back again)
      if (isActivated() && isGenuine(&hr))
      {
         reportActivatedStatus();
      }
      else
      {
          // if we are activated but can't connect to reverify let the user know
          if (isActivated())
              printInternetWarning(std::cerr);

         // show errors that aren't lack of activation
         if (hr != TA_E_ACTIVATE && hr != TA_FAIL)
            std::cerr << errorMessage(hr) << std::endl;

         reportEvaluationStatus();
      }
   }

   return EXIT_SUCCESS;
}


int extendEvaluation(const std::string& key, bool offline)
{
   // validate key size
   if (offline && (key.length() < 35))
   {
      std::cerr << "Invalid key for offline evaluation extension : "
                << key << std::endl;
      return EXIT_FAILURE;
   }
   if (!offline && (key.length() > 34))
   {
      std::cerr << "Invalid key for online evaluation extension : "
                << key << std::endl;
      return EXIT_FAILURE;
   }

   // extend evaluation
   HRESULT hr = ::TA_ExtendTrial(taHandle(), trialFlags(), key.c_str());
   if (hr == TA_OK)
   {
      return status();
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
   if (!prepareForActivation(key, boost::bind(status), &exitStatus))
      return exitStatus;

   // perform the activation
   HRESULT hr = ::TA_Activate(taHandle(), NULL);
   if (hr != TA_OK)
      return reportError("activating product key", hr);

   return status();
}

int activateOfflineRequest(const std::string& key)
{
   int exitStatus;
   if (!prepareForActivation(key, offlineAlreadyActivated, &exitStatus))
      return exitStatus;

   return generateOfflineRequest("activation", boost::bind(
				::TA_ActivationRequestToFile, taHandle(), _1, 
            static_cast<PACTIVATE_OPTIONS>(NULL)));
}

int activateOffline(const std::string& file)
{
   if (!FilePath(file).exists())
   {
      std::cerr << "Error: The specified offline activation file (" << file
                << ") does not exist." << std::endl;
      return EXIT_FAILURE;
   }

   HRESULT hr = ::TA_ActivateFromFile(taHandle(), file.c_str());
   if (hr != TA_OK)
      return reportError("performing offline activation", hr);

   return status();
}

int deactivate()
{
   if (!isActivated())
      return status();

   HRESULT hr = ::TA_Deactivate(taHandle(), 1);
   if (hr != TA_OK)
      return reportError("deactivating product key", hr);

   return status();
}

int deactivateOffline()
{
   return generateOfflineRequest("deactivation",
                                 boost::bind(::TA_DeactivationRequestToFile, 
															taHandle(), _1, 1));
}


} // namespace activation
} // namespace rstudio
