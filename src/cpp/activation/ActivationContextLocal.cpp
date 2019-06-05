/*
 * ActivationContextLocal.cpp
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

#include "ActivationContextLocal.hpp"

#include <gsl/gsl>

#include <boost/format.hpp>
#include <boost/scope_exit.hpp>

#include <core/DateTime.hpp>
#include <core/FileSerializer.hpp>

#include <core/http/Util.hpp>

#include <limelm/TurboActivate.h>

#include "ActivationOptions.hpp"
#include "ActivationVerifyConfig.hpp"

#include "limelm-config.h"
#include "ActivationResult.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace activation {

const char* ActivationContextLocal::s_supportedCommands[] = {
      "activate",
      "activate-offline",
      "activate-offline-request",
      "begin-evaluation-offline",
      "begin-evaluation-request",
      "deactivate",
      "deactivate-offline",
      "extend-evaluation",
      "extend-evaluation-offline",
      "extend-evaluation-request",
      "get-verify",
      "initialize",
      "status",
      "status-offline",
      "verify",
      nullptr
};

ActivationContextLocal::ActivationContextLocal():
      trialFlags_(TA_VERIFIED_TRIAL)
{
}

ActivationContextLocal::~ActivationContextLocal() = default;

core::activation::LicenseError ActivationContextLocal::getLicenseError(HRESULT status) const
{
   switch(status)
   {
      case TA_FAIL:
         return core::activation::LicenseError(core::activation::LicError::FAIL, "Licensing operation failed.");

      case TA_E_PKEY:
         return core::activation::LicenseError(core::activation::LicError::PKEY, "Invalid product key.");

      case TA_E_ACTIVATE:
         return core::activation::LicenseError(core::activation::LicError::ACTIVATE,
                "The product needs to be activated.");

      case TA_E_INET:
         return core::activation::LicenseError(core::activation::LicError::INET,
                "Connection to the server failed. Ensure that you have a working internet "
                "connection, you've configured any required proxies, and your system's root CA "
                "certificate store is up to date; see https://rstudio.org/links/licensing_ssl for "
                "more information.");

      case TA_E_INUSE:
         return core::activation::LicenseError(core::activation::LicError::INUSE,
                "The product key has already been activated with the maximum number of computers.");

      case TA_E_REVOKED:
         return core::activation::LicenseError(core::activation::LicError::REVOKED, "The product key has been revoked.");

      case TA_E_PDETS:
         return core::activation::LicenseError(core::activation::LicError::PDETS,
                "The product details file \"TurboActivate.dat\" failed to load.");

      case TA_E_TRIAL:
         return core::activation::LicenseError(core::activation::LicError::TRIAL,
                "The trial data has been corrupted, using the oldest date possible.");

      case TA_E_TRIAL_EUSED:
         return core::activation::LicenseError(core::activation::LicError::TRIAL_EUSED,
                "The trial extension has already been used.");

      case TA_E_EXPIRED: // same as TA_E_TRIAL_EEXP
         return core::activation::LicenseError(core::activation::LicError::EXPIRED,
                "The activation has expired or the system time has been "
                "tampered with. Ensure your time, timezone, and date "
                "settings are correct. If you're sure the license is not expired, try "
                "performing the following steps, in order: \n\n"
                "1. Fix the timezone on your system.\n"
                "2. Fix the date on your system.\n"
                "3. Fix the time on your system.\n"
                "4. Perform a system restart (important!)");

      case TA_E_COM:
         return core::activation::LicenseError(core::activation::LicError::COM,
                "The hardware id couldn't be generated due to an error in the COM setup.");

      case TA_E_INSUFFICIENT_BUFFER:
         return core::activation::LicenseError(core::activation::LicError::INSUFFICIENT_BUFFER,
                "The buffer size was too small. Create a larger buffer and try again.");

      case TA_E_PERMISSION:
         return core::activation::LicenseError(core::activation::LicError::PERMISSION,
                "Insufficient system permission. Try again with sudo or as the root user");

      case TA_E_INVALID_FLAGS:
         return core::activation::LicenseError(core::activation::LicError::FLAGS,
                "Flags passed to a licensing function were invalid or missing.");

      case TA_E_IN_VM:
         return core::activation::LicenseError(core::activation::LicError::VM,
                "Licensing failed because this program is running inside a "
                "virtual machine. Evaluation inside a virtual machine requires "
                "either internet access or an offline evaluation key. Please "
                "contact RStudio customer support to arrange for evaluation or "
                "activation on this virtual machine.");

      case TA_E_EDATA_LONG:
         return core::activation::LicenseError(core::activation::LicError::EDATA_LONG,
                "The \"extra data\" was too long. You're limited to 255 UTF-8 characters.");

      case TA_E_INVALID_ARGS:
         return core::activation::LicenseError(core::activation::LicError::INVALID_ARGS,
                "The arguments passed to the function are invalid.");

      case TA_E_KEY_FOR_TURBOFLOAT:
         return core::activation::LicenseError(core::activation::LicError::KEY_FOR_TURBOFLOAT,
                "The product key used is for TurboFloat, not TurboActivate.");

      case TA_E_INET_DELAYED:
         return core::activation::LicenseError(core::activation::LicError::INET_DELAYED,
                "TA_E_INET error previously, waiting 5 hours before rechecking on the network.");

      case TA_E_FEATURES_CHANGED:
         return core::activation::LicenseError(core::activation::LicError::FEATURES_CHANGED,
                "Features changed after reactivation");

      case TA_E_ANDROID_NOT_INIT:
         return core::activation::LicenseError(core::activation::LicError::ANDROID_NOT_INIT,
                "Failed to call the TA_InitAndroid() function before using the TurboActivate functions.");

      case TA_E_NO_MORE_DEACTIVATIONS:
         return core::activation::LicenseError(core::activation::LicError::NO_MORE_DEACTIVATIONS,
                "This product key had a limited number of allowed deactivations. "
                "No more deactivations are allowed for the product key. This product "
                "is still activated on this computer.");

      case TA_E_ACCOUNT_CANCELED:
         return core::activation::LicenseError(core::activation::LicError::ACCOUNT_CANCELED,
                "Can't activate because the LimeLM account is cancelled.");

      case TA_E_ALREADY_ACTIVATED:
         return core::activation::LicenseError(core::activation::LicError::ALREADY_ACTIVATED,
                "You can't use a product key because your app is already "
                "activated with a product key. To use a new product key, first "
                "deactivate using either the TA_Deactivate() or "
                "TA_DeactivationRequestToFile().");

      case TA_E_INVALID_HANDLE:
         return core::activation::LicenseError(core::activation::LicError::INVALID_HANDLE,
                "The handle is not valid. To get a handle use TA_GetHandle().");

      case TA_E_ENABLE_NETWORK_ADAPTERS:
         return core::activation::LicenseError(core::activation::LicError::NETWORK_ADAPTERS,
                "There are network adapters on the system that are disabled "
                "and TurboActivate couldn't read their hardware properties "
                "(even after trying and failing to enable the adapters "
                "automatically). Enable the network adapters, re-run the "
                "function, and TurboActivate will be able to remember the "
                "adapters even if the adapters are disabled in the future.");

      case TA_E_ALREADY_VERIFIED_TRIAL:
         return core::activation::LicenseError(core::activation::LicError::ALREADY_VERIFIED_TRIAL,
                "The trial is already a verified trial. You need to use the "
                "TA_VERIFIED_TRIAL flag. Can't downgrade a verified trial to "
                "an unverified trial.");

      case TA_E_TRIAL_EXPIRED:
         return core::activation::LicenseError(core::activation::LicError::TRIAL_EXPIRED,
                "The trial has expired. You must request a trial "
                "extension from RStudio customer support.");

      case TA_E_MUST_SPECIFY_TRIAL_TYPE:
         return core::activation::LicenseError(core::activation::LicError::MUST_SPECIFY_TRIAL_TYPE,
                "You must specify the trial type (TA_UNVERIFIED_TRIAL or "
                "TA_VERIFIED_TRIAL).  And you can't use both flags. Choose one "
                "or the other. We recommend TA_VERIFIED_TRIAL.");

      case TA_E_MUST_USE_TRIAL:
         return core::activation::LicenseError(core::activation::LicError::MUST_USE_TRIAL,
                "You must call TA_UseTrial() before you can get the number of "
                "trial days remaining.");

      case TA_E_NO_MORE_TRIALS_ALLOWED:
         return core::activation::LicenseError(core::activation::LicError::NO_MORE_TRIALS_ALLOWED,
                "In the LimeLM account either the trial days is set to 0, OR "
                "the account is set to not auto-upgrade and thus no more "
                "verified trials can be made.");

      case TA_E_INET_TIMEOUT:
         return core::activation::LicenseError(core::activation::LicError::INET_TIMEOUT,
                "The connection to the server timed out because a long "
                "period of time elapsed since the last data was sent or "
                "received.");

      case TA_E_INET_TLS:
         return core::activation::LicenseError(core::activation::LicError::INET_TLS,
               "The secure connection to the activation servers failed due to a TLS or certificate "
               "error. This is most often caused by MITM (man-in-the-middle) attempts on corporate "
               "networks or, if on Unix operating systems (macOS, Linux, BSD, etc.), it's caused "
               "by out-of-date or missing CA certificates. This means either keeping your system "
               "itself up-to-date, or manually updating the CA certs.");

      case TA_E_BROKEN_WMI:
         return core::activation::LicenseError(core::activation::LicError::BROKEN_WMI,
                "The WMI repository on the computer is broken. To fix the WMI repository "
                "see the instructions here: https://wyday.com/limelm/help/faq/#fix-broken-wmi");

      default:
         return core::activation::LicenseError(core::activation::LicError::FAIL, "Unknown error occurred.");
   }
}

HRESULT ActivationContextLocal::pdetsFromPath(const char* path)
{
   return ::TA_PDetsFromPath(utf8ToPlatform(path).c_str());
}

uint32_t ActivationContextLocal::obtainHandle()
{
   uint32_t handle =
         ::TA_GetHandle(utf8ToPlatform(LIMELM_VERSION_GUID).c_str());
   if (handle == 0)
   {
      // if we still don't have a handle, emit an error for attribution in
      // downstream failures
      reportError("obtaining handle", TA_E_INVALID_HANDLE);
   }
   return handle;
}

// read the current product key (returns <unknown> if it can't be ascertained)
std::string ActivationContextLocal::getProductKey()
{
   PLATFORM_STR key;
   int pkeySize = ::TA_GetPKey(handle(), nullptr, 0);
   std::vector<PLATFORM_CHAR> pkeyBuffer(pkeySize);
   HRESULT hr = ::TA_GetPKey(handle(), &(pkeyBuffer[0]), gsl::narrow_cast<int>(pkeyBuffer.size()));
   if (hr == TA_OK)
   {
      std::copy(pkeyBuffer.begin(),
                pkeyBuffer.end()-1,
                std::back_inserter(key));
   }
   else
   {
      key = utf8ToPlatform("<unknown>");
      reportError("reading product key", hr);
   }

   return platformToUtf8(key);
}

HRESULT ActivationContextLocal::getFeatureValue(const PLATFORM_CHAR* name,
                                                PLATFORM_CHAR* buffer,
                                                int bufSize)
{
   return ::TA_GetFeatureValue(handle(), name, buffer, bufSize);
}

int ActivationContextLocal::generateOfflineRequest(const std::string& type,
                           boost::function<HRESULT(STRCTYPE)> generator)
{
   // create a temporary file for the request
   FilePath tempFilePath;
   Error error = FilePath::tempFilePath(&tempFilePath);
   if (error)
   {
      reportError("generating temporary offline request file",
                  core::activation::LicError::FAIL,
                  error.summary());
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
#if _WIN32
   HRESULT hr = generator(tempFilePath.absolutePathW().c_str());
#else
   HRESULT hr = generator(tempFilePath.absolutePath().c_str());
#endif
   if (hr != TA_OK)
   {
      reportFailed("generating offline " + type + " request", hr);
      return EXIT_FAILURE;
   }

   // read the file back in
   std::string requestFile;
   error = core::readStringFromFile(tempFilePath, &requestFile);
   if (error)
   {
      std::stringstream msg;
      msg << "Error reading offline " + type + " request ("
          << error.summary() << ")";
      reportFailed("generating offline", core::activation::LicError::FAIL, msg.str());
      return EXIT_FAILURE;
   }

   if (result().getOutputFormat() == OutputFormat::JSON)
   {
      json::Object offlineJson;
      result().appendSuccess(&offlineJson);
      offlineJson["request"] = requestFile;
      result().emitJson(offlineJson);
      return EXIT_SUCCESS;
   }

   // write it to stdout
   std::cout << std::endl << requestFile << std::endl << std::endl;

   return EXIT_SUCCESS;
}

bool ActivationContextLocal::prepareForActivation(
      const std::string& key,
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
         std::stringstream msg;
         msg << "Error: Already activated with another key (" << getProductKey() << ")\n"
             << "You can use the license-manager deactivate command "
             << "to remove the existing activation";
         reportFailed("activate", core::activation::LicError::ALREADY_ACTIVATED, msg.str());
         *pExitStatus = EXIT_FAILURE;
         return false;
      }
   }

   // verify and store key
   HRESULT hr = ::TA_CheckAndSavePKey(handle(), utf8ToPlatform(key).c_str(),
                                      licensingMode());
   if (hr != TA_OK)
   {
      reportFailed("validating product key", hr);
      *pExitStatus = EXIT_FAILURE;
      return false;
   }
   else
   {
      // callers are responsible for reporting success
      *pExitStatus = EXIT_SUCCESS;
      return true;
   }
}

HRESULT ActivationContextLocal::trialDaysRemaining(uint32_t* pDaysRemaining)
{
   HRESULT hr = ::TA_TrialDaysRemaining(handle(), trialFlags_, pDaysRemaining);
   if (hr == TA_E_MUST_USE_TRIAL && trialFlags_ == TA_VERIFIED_TRIAL)
   {
      // no verified trial -- how about an unverified trial?
      trialFlags_ = TA_UNVERIFIED_TRIAL;
      hr = ::TA_TrialDaysRemaining(handle(), trialFlags_, pDaysRemaining);

      // didn't help, reset trial flags
      if (hr != TA_OK)
         trialFlags_ = TA_VERIFIED_TRIAL;

      // if a verified trial already existed, reset result code as well
      if (hr == TA_E_ALREADY_VERIFIED_TRIAL)
         hr = TA_E_MUST_USE_TRIAL;
   }
   return hr;
}

HRESULT ActivationContextLocal::trialDaysRemaining(bool retry, uint32_t* pDaysRemaining)
{
   HRESULT hr = trialDaysRemaining(pDaysRemaining);
   if (hr == TA_E_MUST_USE_TRIAL && retry)
   {
      // we need to initialize to go further, and we need root access to
      // initialize
      if (!effectiveUserHasSufficientPriv())
      {
         reportError("trial days", core::activation::LicError::PERMISSION,
                     "Licensing is not yet initialized. Run the 'initialize' "
                     "command from a privileged account to initialize the "
                     "license manager.");
         return TA_FAIL;
      }

      // this indicates that the trial hasn't actually started yet, so try to
      // initialize the license manager to get the trial running
      hr = beginTrial();

      if (hr != TA_OK)
         return hr;

      // we initialized, so try again (only once, a second failure with the
      // same code does not bode well)
      return trialDaysRemaining(false /* don't retry */, pDaysRemaining);
   }
   else if (hr != TA_OK && retry)
   {
      std::stringstream msg;
      msg << "Error checking trial days remaining ("
          << getLicenseError(hr).message << ")";
      reportError("trial days", core::activation::LicError::FAIL, msg.str());
   }
   return hr;
}

// quick offline check for activation status
bool ActivationContextLocal::isActivated(HRESULT* pHR)
{
   HRESULT hr;
   if (pHR == nullptr)
      pHR = &hr;

   *pHR = ::TA_IsActivated(handle());
   return *pHR == TA_OK;
}

bool ActivationContextLocal::isGenuine(HRESULT* pHR)
{
   HRESULT hr;
   if (pHR == nullptr)
      pHR = &hr;

   *pHR = ::TA_IsGenuine(handle());
   return (*pHR == TA_OK || *pHR == TA_E_FEATURES_CHANGED);
}

int ActivationContextLocal::offlineAlreadyActivated()
{
   reportActivatedStatus(false);
   return EXIT_SUCCESS;
}

void ActivationContextLocal::printInternetWarning(std::ostream& os)
{
   os << "The product is activated however the license manager "
      << "is currently unable to connect to the license server "
      << "to verify the activation." << std::endl << std::endl;

   os << " Please ensure that you can make a connection to the activation "
      << "server and then re-activate the product." << std::endl << std::endl;

   os << " If internet connections are permanently unavailable on this system "
      << "you should re-activate using an offline activation (see the "
      << "License Management chapter of the server Admin Guide for details "
      << "on offline activation).";
}

void ActivationContextLocal::setProxy(const std::string& proxy)
{
   PLATFORM_STR proxyValue(utf8ToPlatform(proxy));
   HRESULT hr = ::TA_SetCustomProxy(proxyValue.c_str());
   if (hr != TA_OK)
   {
      std::stringstream msg;
      msg << "Error setting proxy to " << proxy
          << std::endl << std::endl
          << "Proxy should be specified in the form: "
          << "http://username:password@host:port/"
          << std::endl << std::endl
          << "Example 1 (just a host): http://127.0.0.1/"
          << std::endl
          << "Example 2 (host and port): http://127.0.0.1:8080/"
          << std::endl
          << "Example 3 (all 3): http://user:pass@127.0.0.1:8080/"
          << std::endl << std::endl
          << "If the port is not specified it will default to 1080";
      reportError("set proxy", getLicenseError(hr).licError, msg.str());
   }
}

bool ActivationContextLocal::hasProductKey()
{
   // first, check to see if we're already initialized with a product key; if
   // we are, then don't try to start a trial
   std::string key;
   int pkeySize = ::TA_GetPKey(handle(), nullptr, 0);
   if (pkeySize > 0)
   {
      std::vector<PLATFORM_CHAR> pkeyBuffer(pkeySize);
      HRESULT hr = ::TA_GetPKey(handle(),
                                &(pkeyBuffer[0]),
                                gsl::narrow_cast<int>(pkeyBuffer.size()));
      if (hr == TA_OK)
      {
         // we have a product key, already initialized
         return true;
      }
   }

   // no product key
   return false;
}

HRESULT ActivationContextLocal::beginTrial()
{
   // determine activation context
   uint32_t flags = licensingMode();

   // call check and save product key with an invalid key to initialize the
   // activation context (so subsequent calls don't require root). This will be
   // an error but will still initialize the context correctly
   ::TA_CheckAndSavePKey(handle(), nullptr, flags);

   // initialize trial context; try for a verified trial
   HRESULT hr = ::TA_UseTrial(handle(), flags | trialFlags_, nullptr);

   // if we failed due to network connectivity, fall back to an unverified
   // trial (note that this will fail if a verified trial was established
   // at some point in the past)
   if (hr == TA_E_INET && trialFlags_ == TA_VERIFIED_TRIAL)
   {
      trialFlags_ = TA_UNVERIFIED_TRIAL;
      hr = ::TA_UseTrial(handle(),
            flags | trialFlags_ | TA_DISALLOW_VM,
            nullptr);

      // restore trial flags if not successful
      if (hr != TA_OK)
         trialFlags_ = TA_VERIFIED_TRIAL;
   }

   return hr;
}

int ActivationContextLocal::initialize()
{
   // short circuit if we already have a product key
   if (hasProductKey())
   {
      result().reportSuccess();
      return EXIT_SUCCESS;
   }

   // attempt to begin a trial
   HRESULT hr = beginTrial();

   if (hr != TA_OK)
   {
      reportFailed("beginning a trial", hr);
      return EXIT_FAILURE;
   }
   else
   {
      result().reportSuccess();
      return EXIT_SUCCESS;
   }
}

int ActivationContextLocal::verify(bool sign)
{
   bool connectivityIssue = false;

   // Set proxy if necessary: "verify" is the only license-manager command that uses
   // the proxy stored in the verifyConfig: for server scenarios, this is set to the
   // proxy that was specified via --proxy command-line argument to a **previous**
   // command such as activate and deactivate. "Verify" is invoked by the
   // server code without any --proxy option, so uses the last-known-good proxy.
   std::string proxy = verifyConfig().proxy();
   if (!proxy.empty())
      setProxy(proxy);

   // do verification (skip inet errors if offline)
   GENUINE_OPTIONS options;
   options.nLength = sizeof(GENUINE_OPTIONS);
   options.flags = TA_SKIP_OFFLINE;
   options.nDaysBetweenChecks = 90;
   options.nGraceDaysOnInetErr = 14;
   HRESULT hr = ::TA_IsGenuineEx(handle(), &options);

   // report as necessary
   if (hr == TA_OK || hr == TA_E_FEATURES_CHANGED ||
       hr == TA_E_INET || hr == TA_E_INET_DELAYED)
   {
      if (hr == TA_E_INET || hr == TA_E_INET_DELAYED)
      {
         connectivityIssue = true;
         std::stringstream msg;
         printInternetWarning(msg);
         reportError("verify", getLicenseError(hr).licError, msg.str());
      }
      reportActivatedStatus(sign, connectivityIssue);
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
         reportActivatedStatus(sign, connectivityIssue);
      }
      else
      {
         // if we are activated but can't connect to reverify let the user know
         if (isActivated())
         {
            connectivityIssue = true;
            std::stringstream msg;
            printInternetWarning(msg);
            reportError("verify", core::activation::LicError::INET, msg.str());
         }
         // log errors that aren't lack of activation
         if (hr != TA_E_ACTIVATE && hr != TA_FAIL)
            reportError("verify", hr);

         // prefetch trial days remaining; triggers auto retry that starts an
         // eval if one hasn't started yet
         uint32_t days = 0;
         trialDaysRemaining(true /* retry */, &days);

         reportEvaluationStatus(sign, connectivityIssue);
      }
   }
   return EXIT_SUCCESS;
}

int ActivationContextLocal::status()
{
   return verify(false);
}

// There are several possible permutations for this function:
//
// trial type | offline | extension key
// -----------+---------+--------------
// verified   | no      | XXXX-YYYY-ZZZZ-...
// verified   | yes     | file; response from extend-evaluation-request
// unverified | no      | XXXX-YYYY-ZZZZ-...
// unverified | yes     | long base64 block

int ActivationContextLocal::extendEvaluation(
      const std::string& key, bool offline)
{
   // check trial days remaining; this has the side effect of loading trialFlags_ with the correct
   // type of trial
   uint32_t daysRemaining = 0;
   HRESULT hr = trialDaysRemaining(&daysRemaining);

   // ensure there's a trial to extend
   if (hr == TA_E_MUST_USE_TRIAL)
   {
      std::string msg = "There is currently no trial on this machine to extend. Run the 'initialize' "
                        "command as a privileged user to create one.";
      reportFailed("extend evaluation", getLicenseError(hr).licError, msg);
      return EXIT_FAILURE;
   }

   if (offline)
   {
      if (trialFlags_ & TA_VERIFIED_TRIAL)
      {
         // can't extend a verified trial until it has expired
         if (daysRemaining > 0)
         {
            std::stringstream msg;
            msg << "There are " << daysRemaining << " days left in the trial. You cannot "
                   "extend this trial until it has expired.";
            reportFailed("extend offline evaluation", getLicenseError(hr).licError, msg.str());
            return EXIT_FAILURE;
         }

         // verified trials do not support offline extensions, but we can try to begin a new
         // trial with the given "extension" key (which should be a file)
         return beginEvaluationOffline("extending evaluation", key);
      }
      // not a verified trial, so should be a long base 64 key for extending offline unverified
      // trials; validate key size
      if (key.length() < 35)
      {
         std::stringstream msg;
         msg << "Invalid key for offline evaluation extension : " << key;
         reportFailed("extend evaluation", core::activation::LicError::PKEY, msg.str());
         return EXIT_FAILURE;
      }
   }
   if (!offline && (key.length() > 34))
   {
      std::stringstream msg;
      msg << "Invalid key for online evaluation extension : " << key;
      reportFailed("extend evaluation", core::activation::LicError::PKEY, msg.str());
      return EXIT_FAILURE;
   }

   // extend evaluation
   hr = ::TA_ExtendTrial(handle(), trialFlags_, utf8ToPlatform(key).c_str());
   if (hr == TA_OK)
   {
      return status();
   }
   else
   {
      reportFailed("attempting to extend evaluation", hr);
      return EXIT_FAILURE;
   }
}

int ActivationContextLocal::extendEvaluationRequest()
{
   uint32_t daysRemaining = 0;
   HRESULT hr = trialDaysRemaining(&daysRemaining);
   if (hr == TA_E_MUST_USE_TRIAL)
   {
      reportFailed("evaluation", getLicenseError(hr).licError,
            "There is no trial on this machine to extend. You can begin one using the "
            "'initialize' command as a privileged user.");
      return EXIT_FAILURE;
   }
   else if (hr == TA_OK)
   {
      if (trialFlags_ & TA_UNVERIFIED_TRIAL)
      {
         reportFailed("evaluation", core::activation::LicError::FAIL,
                      "This type of trial can't be extended with the 'extend-evaluation-request' "
                      "command. Request an offline trial extension key from customer support and "
                      "use the 'extend-evaluation-offline' command instead.");
         return EXIT_FAILURE;
      }
      if (daysRemaining > 0)
      {
         std::stringstream msg;
         msg << "Warning: There are still " << daysRemaining << " days remaining in your "
                "trial. We will generate an extension request, but you will not be able to "
                "apply the response until your trial has fully expired.";
         reportError("evaluation", core::activation::LicError::ALREADY_VERIFIED_TRIAL, msg.str());
      }
   }
   // This is similar to beginEvaluationRequest; the primary difference is that it doesn't refuse to
   // run if a trial is already on the machine. This is required to support offline extensions for
   // verified trials (which can only be extended by starting a "new" trial over an expired one).
   return generateOfflineRequest("evaluation", boost::bind(
            ::TA_UseTrialVerifiedRequest, handle(), _1,
            static_cast<STRCTYPE>(nullptr)));
}

int ActivationContextLocal::activate(const std::string& key)
{
   int exitStatus;
   if (!prepareForActivation(key, boost::bind(
               &ActivationContextLocal::status, this), &exitStatus))
      return exitStatus;

   // perform the activation
   HRESULT hr = ::TA_Activate(handle(), nullptr);
   if (hr != TA_OK)
   {
      reportFailed("activating product key", hr);
      return EXIT_FAILURE;
   }

   return status();
}

int ActivationContextLocal::activateOfflineRequest(const std::string& key)
{
   int exitStatus;
   if (!prepareForActivation(key, boost::bind(
               &ActivationContextLocal::offlineAlreadyActivated, this),
               &exitStatus))
      return exitStatus;

   return generateOfflineRequest("activation", boost::bind(
            ::TA_ActivationRequestToFile, handle(), _1,
            static_cast<PACTIVATE_OPTIONS>(nullptr)));
}

int ActivationContextLocal::beginEvaluationRequest()
{
   // ensure that we don't already have a trial
   uint32_t daysRemaining = 0;
   HRESULT hr = trialDaysRemaining(&daysRemaining);
   if (hr == TA_E_MUST_USE_TRIAL)
   {
      return generateOfflineRequest("evaluation", boost::bind(
               ::TA_UseTrialVerifiedRequest, handle(), _1,
               static_cast<STRCTYPE>(nullptr)));
   }
   else
   {
      std::stringstream msg;
      msg << "Error: This machine has already had a trial; you cannot "
         "begin a new trial. Use the extend-evaluation, extend-evaluation-request, and/or "
         "extend-evaluation-offline commands to extend the trial already on the "
         "machine.";
      reportFailed("begin trial", core::activation::LicError::TRIAL, msg.str());
      return EXIT_FAILURE;
   }
}

int ActivationContextLocal::beginEvaluationOffline(const std::string& type,
      const std::string& file)
{
   if (!FilePath(file).exists())
   {
      std::stringstream msg;
      msg << "Error: The specified offline evaluation file (" << file << ") does not exist.";
      reportFailed("begin offline evaluation", core::activation::LicError::FAIL, msg.str());
      return EXIT_FAILURE;
   }

   // this operation is only relevant for verified trials
   HRESULT hr = ::TA_UseTrialVerifiedFromFile(
            handle(),
            utf8ToPlatform(file).c_str(),
            TA_VERIFIED_TRIAL | licensingMode());
   if (hr != TA_OK)
   {
      reportFailed("begin offline activation", hr);
      return EXIT_FAILURE;
   }

   return status();
}

int ActivationContextLocal::activateOffline(const std::string& file)
{
   if (!FilePath(file).exists())
   {
      std::stringstream msg;
      msg << "Error: The specified offline activation file (" << file
          << ") does not exist.";
      reportFailed("offline activation", core::activation::LicError::FAIL, msg.str());
      return EXIT_FAILURE;
   }

   HRESULT hr = ::TA_ActivateFromFile(handle(), utf8ToPlatform(file).c_str());
   if (hr != TA_OK)
   {
      reportFailed("offline activation", hr);
      return EXIT_FAILURE;
   }

   return status();
}

int ActivationContextLocal::deactivate()
{
   if (!isActivated())
      return status();

   HRESULT hr = ::TA_Deactivate(handle(), 1);
   if (hr != TA_OK)
   {
      reportFailed("deactivating product key", hr);
      return EXIT_FAILURE;
   }

   return status();
}

int ActivationContextLocal::deactivateOffline()
{
   return generateOfflineRequest("deactivation",
                                 boost::bind(::TA_DeactivationRequestToFile,
                                             handle(), _1, 1));
}

int ActivationContextLocal::dispatchCommand(const std::string& command,
      const std::string& argument)
{
   // dispatch command
   if (command == "verify")
   {
      return verify(true /*sign*/);
   }
   if (command == "initialize")
   {
      return initialize();
   }
   else if (command == "status")
   {
      return status();
   }
   else if (command == "status-offline")
   {
      return status();
   }
   else if (command == "extend-evaluation" ||
            command == "extend-evaluation-offline")
   {
      // determine offline status
      bool offline = command == "extend-evaluation-offline";

      if (verifyArgumentProvided("key", command, argument))
      {
         int status = extendEvaluation(argument, offline);

         // update verify config for eval extension
         if (status == EXIT_SUCCESS)
         {
            updateVerifyConfig(offline);
            result().reportSuccess();
            return EXIT_SUCCESS;
         }

         return status;
      }
      else
      {
         return EXIT_FAILURE;
      }
   }
   else if (command == "extend-evaluation-request")
   {
      return extendEvaluationRequest();
   }
   else if (command == "begin-evaluation-request")
   {
      return beginEvaluationRequest();
   }
   else if (command == "begin-evaluation-offline")
   {
      if (verifyArgumentProvided("file", command, argument))
      {
         return beginEvaluationOffline("beginning evaluation", argument);
      }
      else
      {
         return EXIT_FAILURE;
      }
   }
   else if (command == "activate")
   {
      if (verifyArgumentProvided("key", command, argument))
      {
         int status = activate(argument);

         // update verify config for successful online activation
         if (status == EXIT_SUCCESS)
            updateVerifyConfig(false);

         return status;
      }
      else
      {
         return EXIT_FAILURE;
      }
   }
   else if (command == "activate-offline-request")
   {
      if (verifyArgumentProvided("key", command, argument))
         return activateOfflineRequest(argument);
      else
         return EXIT_FAILURE;
   }
   else if (command == "activate-offline")
   {
      if (verifyArgumentProvided("file", command, argument))
      {
         int status = activateOffline(argument);

         // update verify config for successful offline activation
         if (status == EXIT_SUCCESS)
            updateVerifyConfig(true);

         return status;
      }
      else
      {
         return EXIT_FAILURE;
      }
   }
   else if (command == "deactivate")
   {
      int status = deactivate();

      // update verify config for successful online deactivation
      if (status == EXIT_SUCCESS)
         updateVerifyConfig(false);

      return status;
   }
   else if (command == "deactivate-offline")
   {
      int status = deactivateOffline();

      // update verify config for successful offline deactivation
      if (status == EXIT_SUCCESS)
         updateVerifyConfig(true);

      return status;
   }

   // invalid command (should never happen as we test for valid commands
   // prior to dispatching)
   std::stringstream msg;
   msg << "Unknown command '" << command << "'.";
   reportFailed("license-manager", core::activation::LicError::FAIL, msg.str());
   return EXIT_FAILURE;
}

HRESULT ActivationContextLocal::trialDays(uint32_t* pDaysRemaining)
{
   return trialDaysRemaining(pDaysRemaining);
}

std::string ActivationContextLocal::trialType()
{
   return trialFlags_ == TA_VERIFIED_TRIAL ?  "Verified" : "Unverified";
}

bool ActivationContextLocal::hasTrial()
{
   uint32_t daysRemaining = 0;
   return trialDaysRemaining(&daysRemaining) != TA_E_MUST_USE_TRIAL;
}

double ActivationContextLocal::expirationTime()
{
   return expirationTimeFromField();
}

std::string ActivationContextLocal::licenseEngineVersion()
{
   // Determine the version of TurboActivate in use. 
   uint32_t major = 0, minor = 0, build = 0, revision = 0;
   ::TA_GetVersion(&major, &minor, &build, &revision);
   std::ostringstream oss;
   oss << major << "." << minor << "." << build << "." << revision;
   return oss.str();
}

} // namespace rstudio
} // namespace activation
