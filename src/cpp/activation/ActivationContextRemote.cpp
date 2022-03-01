/*
 * ActivationContextRemote.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include "ActivationContextRemote.hpp"
#include "ActivationVerifyConfig.hpp"

#ifdef _WIN32
#include <thread>
#include <csignal>
#endif

#include <boost/bind/bind.hpp>
#include <boost/regex.hpp>

#include <limelm/TurboFloat.h>

#include <core/Algorithm.hpp>
#include <core/DateTime.hpp>
#include <core/Log.hpp>

#include <shared_core/SafeConvert.hpp>

#include "limelm-config.h"
#include "ActivationResult.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace activation {
namespace {


// clean up memory used by turbofloat
void cleanupTFMemory()
{
   // REVIEW: TF_Cleanup frequently hangs on Win32, and occasionally crashes on Linux.
   // We're about to exit program in all current uses so not worried about memory leaks.
   //
   // Supposed to be fixed in TurboFloat 4.1 release:
   // https://wyday.com/forum/viewtopic.php?f=3&t=27776&p=45661&hilit=tf_cleanup+tf_cleanup+crashes#p45661
#ifdef NEVER_DEFINE
   HRESULT hr = ::TF_Cleanup();
   if (hr != TF_OK)
   {
      reportError("cleaning up licensing memory", hr);
   }
#endif // NEVER_DEFINE
}

// callback used during normal acquire-and-hold lease operations
void leaseCallbackEx(uint32_t status, void* pCtx) 
{
   // cast context pointer to activation context
   if (pCtx == nullptr)
      return;
   auto pActCtx = static_cast<ActivationContextRemote*>(pCtx);

   // pass along status
   pActCtx->leaseCallback(status);
}

} // anonymous namespace

const char* ActivationContextRemote::s_supportedCommands[] = {
      "acquire-lease",
      "acquire-lease-verbose",
      "clear-license-server",
      "license-server",
      "status-remote",
      nullptr
};

ActivationContextRemote::ActivationContextRemote():
   haveLease_(false),
   retrySeconds_(10),
   retries_(0),
   service_(),
   timer_(service_)
{
}

ActivationContextRemote::~ActivationContextRemote() = default;

uint32_t ActivationContextRemote::obtainHandle()
{
   uint32_t handle = ::TF_GetHandle(utf8ToPlatform(LIMELM_VERSION_GUID).c_str());
   if (handle == 0)
   {
      // if we still don't have a handle, emit an error for attribution in
      // downstream failures
      reportError("obtaining handle", TF_E_INVALID_HANDLE);
   }
   return handle;
}

std::string ActivationContextRemote::getSavedServer()
{
   // size conservatively (max length of a FQDN is 255)
   PLATFORM_CHAR host[512];
   unsigned short port = 0;

   // try to look up the saved server
   HRESULT hr = ::TF_GetServer(handle(), host, 512, &port);

   // an empty result is expected if there's no server configured
   if (hr == TF_E_SERVER)
      return "";

   // all other errors should be reported
   if (hr != TF_OK)
   {
      reportError("looking up saved licensing server", hr);
      return "";
   }

   // add port if specified, and we have a host
   PLATFORM_STR hostStr(host);
   std::string address(platformToUtf8(hostStr));
   if (port != 0 && !address.empty())
      address += ":" + safe_convert::numberToString(port);

   return address;
}

bool ActivationContextRemote::hasSavedServer()
{
   if (verifyConfig().licenseMode() == kLicenseModeLocal)
   {
      // Ignore a saved server if we're in explicit local license mode.
      return false;
   }

   return !getSavedServer().empty();
}

HRESULT ActivationContextRemote::pdetsFromPath(const char* path)
{
   return ::TF_PDetsFromPath(utf8ToPlatform(path).c_str());
}

void ActivationContextRemote::setProxy(const std::string& proxy)
{
   PLATFORM_STR proxyValue(utf8ToPlatform(proxy));
   HRESULT hr = ::TF_SetCustomProxy(proxyValue.c_str());
   if (hr != TF_OK)
   {
      reportProxyError(proxy, getLicenseError(hr));
   }
}

core::activation::LicenseError ActivationContextRemote::getLicenseError(HRESULT status) const
{
   switch(status)
   {
      case TF_FAIL:
         return core::activation::LicenseError(core::activation::LicError::FAIL, "Licensing operation failed.");

      case TF_E_SERVER:
         return core::activation::LicenseError(core::activation::LicError::NO_SERVER,
                "There's no server specified. You must use the "
                "license-server command at least once to set the "
                "RStudio License Server from which to obtain licenses.");

      case TF_E_NO_CALLBACK:
         return core::activation::LicenseError(core::activation::LicError::NO_CALLBACK,
                "You didn't specify a callback. Do so using the "
                "TF_SetLeaseCallback() or TF_SetLeaseCallbackEx() "
                "function.");

      case TF_E_INET:
         return core::activation::LicenseError(core::activation::LicError::INET,
                "Connection to the RStudio License Server failed.");

      case TF_E_NO_FREE_LEASES:
         return core::activation::LicenseError(core::activation::LicError::NO_FREE_LEASES,
                "There are no more free leases available from the RStudio "
                "License Server. Either increase the number of allowed "
                "floating licenses for the server or wait for one of the "
                "other leases to expire.");

      case TF_E_LEASE_EXISTS:
         return core::activation::LicenseError(core::activation::LicError::LEASE_EXISTS,
                "The lease has already been acquired. The lease is "
                "automatically renewed when it needs to be based on the "
                "information the RStudio License Server provides.");

      case TF_E_WRONG_TIME:
         return core::activation::LicenseError(core::activation::LicError::WRONG_TIME,
                "This computer's system time is more than 5 minutes "
                "(before/after) different from the RStudio License Server's "
                "system time. Make sure the server's Date, Time, and "
                "Timezone are set correctly and make sure this computer's "
                "Date, Time, and Timezone are set correctly. \n\n"

                "Note that this product and the RStudio License Server work "
                "even if the timezones of the computer/server are different. "
                "In other words, your RStudio License Server could be hosted "
                "in France and have a client computer running in New York "
                "(a 6 hour time difference) and everything will work fine "
                "provided both server and computer have their date, time, "
                "and timezones correctly configured.");

      case TF_E_PDETS:
         return core::activation::LicenseError(core::activation::LicError::PDETS,
                "The product details file 'license-manager.conf' failed to load.");

      case TF_E_INVALID_HANDLE:
         return core::activation::LicenseError(core::activation::LicError::INVALID_HANDLE,
                "The handle is not valid. To get a handle use TF_GetHandle().");

      case TF_E_NO_LEASE:
         return core::activation::LicenseError(core::activation::LicError::NO_LEASE,
                "There's no lease. You must first have a lease before you can "
                "drop it or get information on it.");

      case TF_E_COM:
         return core::activation::LicenseError(core::activation::LicError::COM,
                "The hardware id couldn't be generated due to an error in "
                "the COM setup.  Re-enable Windows Management "
                "Instrumentation (WMI) in your group policy editor or reset "
                "the local group policy to the default values. Contact your "
                "system admin for more information. \n\n"

                "This error can also be caused by the user (or another "
                "program) disabling the Windows Management Instrumentation "
                "service. Make sure the Startup type is set to Automatic "
                "and then start the service. \n\n"

                "To further debug WMI problems open the 'Computer "
                "Management' (compmgmt.msc), expand the 'Services and "
                "Applications', right click 'WMI Control' click 'Properties' "
                "and view the status of the WMI.");

      case TF_E_INSUFFICIENT_BUFFER:
         return core::activation::LicenseError(core::activation::LicError::INSUFFICIENT_BUFFER,
                "The the buffer size was too small. Create a larger buffer and try again.");

      case TF_E_PERMISSION:
         return core::activation::LicenseError(core::activation::LicError::PERMISSION,
                "Insufficient system permission. Either start your process "
                "as an admin / elevated user or call the function again with "
                "the TF_USER flag instead of the TF_SYSTEM flag.");

      case TF_E_INVALID_FLAGS:
         return core::activation::LicenseError(core::activation::LicError::INVALID_FLAGS,
                "The flags you passed to SaveServer(...) were invalid or "
                "missing.  Flags like TF_SYSTEM and TF_USER are mutually "
                "exclusive -- you can only use one or the other.");

      case TF_E_WRONG_SERVER_PRODUCT:
         return core::activation::LicenseError(core::activation::LicError::WRONG_SERVER_PRODUCT,
                "The RStudio License Server you're trying to contact can't "
                "give license leases for this product version.");

      case TF_E_INET_TIMEOUT:
         return core::activation::LicenseError(core::activation::LicError::INET_TIMEOUT,
                "The connection to the server timed out because a long "
                "period of time elapsed since the last data was sent or "
                "received.");

      case TF_E_UPGRADE_LIBRARY:
         return core::activation::LicenseError(core::activation::LicError::UPGRADE_LIBRARY,
                "The RStudio product you're currently using cannot be "
                "used to communicate with the RStudio License Server "
                "instance. Make sure you're running matching product and "
                "license server versions.");

      case TF_E_USERNAME_NOT_ALLOWED:
         return core::activation::LicenseError(core::activation::LicError::USERNAME_NOT_ALLOWED,
                "The current user cannot request a license lease from the "
                "server because their username has not been added to the "
                "list of approved usernames.");

      case TF_E_ENABLE_NETWORK_ADAPTERS:
         return core::activation::LicenseError(core::activation::LicError::NETWORK_ADAPTERS,
                "There are network adapters on the system that are disabled "
                "and their properties could not be read.  (even after trying "
                "and failing to enable the adapters automatically). Enable "
                "the network adapters, re-run the function, and we will be "
                "able to remember the adapters even if the adapters are "
                "disabled in the future. \n\n"

                "The network adapters do not need an active Internet "
                "connections. They just need to not be disabled. Whether "
                "they are or are not connected to the internet/intranet is "
                "not important and does not affect this error code at all. \n\n"

                "On Linux you'll get this error if you don't have any real "
                "network adapters attached.  For example if you have no "
                "eth[x], wlan[x], en[x], wl[x], ww[x], or sl[x] "
                "network interface devices.");

      case TF_E_BAD_HOST_ADDRESS:
         return core::activation::LicenseError(core::activation::LicError::BAD_HOST_ADDRESS,
               "The license server was specified in the wrong format. It should "
               "not contain a leading protocol prefix (e.g. http://) or a trailing "
               "port number (e.g. :443).");

      case TF_E_CLIENT_IPC:         
         return core::activation::LicenseError(core::activation::LicError::CLIENT_IPC,
               "An error occurred while the license client library was trying "
               "use interprocess communication facilities. These are needed to "
               "coordinate between multiple client-program instances running in "
               "the same operating-system session.");

      case TF_E_SERVER_UUID_MISMATCH:
         return core::activation::LicenseError(core::activation::LicError::SERVER_UUID_MISMATCH,
               "The host_address value passed to SaveServer(...) contained an invalid "
               "'server' parameter. (The 'server' parameter is used with the hosted "
               "version of the license server.) ");

      case TF_E_BROKEN_WMI:
         return core::activation::LicenseError(core::activation::LicError::BROKEN_WMI,
                "The WMI repository on the computer is broken. To fix the WMI repository "
                "see the instructions here: https://wyday.com/limelm/help/faq/#fix-broken-wmi");

      case TF_E_INET_TLS:
         return core::activation::LicenseError(core::activation::LicError::INET_TLS,
               "The secure connection to the activation servers failed due to a TLS or certificate "
               "error. This is most often caused by MITM (man-in-the-middle) attempts on corporate "
               "networks or, if on Unix operating systems (macOS, Linux, BSD, etc.), it's caused "
               "by out-of-date or missing CA certificates. This means either keeping your system "
               "itself up-to-date, or manually updating the CA certs.");

      default:
         return core::activation::LicenseError(core::activation::LicError::FAIL, "Unknown error occurred.");
   }
}

void ActivationContextRemote::notifyExpired(core::activation::LicError resultCode)
{
   // remember that we lost the lease
   haveLease_ = false;

   // send notification to licensing client
   json::Object statusJson;
   statusJson["status"] = "expired";
   statusJson["ts"] = date_time::millisecondsSinceEpoch();
   statusJson["result"] = static_cast<int>(resultCode);
   result().emitSignedJson(statusJson);
}

void ActivationContextRemote::notifyActivated()
{
   // remember that we have the lease
   haveLease_ = true;

   // send notification to licensing client
   json::Object statusJson = buildActivatedStatus();
   statusJson["ts"] = date_time::millisecondsSinceEpoch();
   result().emitSignedJson(statusJson);
}

void ActivationContextRemote::setRetryTimer(bool reset) 
{
   // reset the counter if this is the first in a sequence of retries
   if (reset)
      retries_ = 0;
   else
      retries_++;

   // if caller has asked not to retry, then don't
   if (retrySeconds_ == 0)
      return;

   // start the timer
   timer_.expires_from_now(boost::posix_time::seconds(retrySeconds_));
   timer_.async_wait(boost::bind(
            &ActivationContextRemote::retryLeaseAcquisition, this, _1));
}

void ActivationContextRemote::retryLeaseAcquisition(
      const boost::system::error_code& error)
{
   if (error)
   {
      // log all errors except cancel, which is expected since we are likely
      // to cancel the timer if still retrying after shutdown
      if (error != boost::system::errc::operation_canceled)
         LOG_ERROR(Error(error, ERROR_LOCATION));
      return;
   }

   // attempt to re-establish the lease
   HRESULT hr = ::TF_RequestLease(handle());
   if (hr != TF_OK)
   {
      if (verbose_)
         notifyExpired(getLicenseError(hr).licError);

      // failed, try again. 
      setRetryTimer(false /* reset retry counter */);
   }
   else
   {
      // emit a warning message for logging (this isn't really a warning but
      // is needed to conclude the warning logged when the retry period 
      // begins)
      LOG_WARNING_MESSAGE("Successfully acquired license lease after " +
         safe_convert::numberToString(retrySeconds_ * retries_) + " seconds");

      // let the client know the lease has been successfully established
      notifyActivated();
   }
}

void ActivationContextRemote::leaseCallback(uint32_t status)
{
    switch (status)
    {
       case TF_CB_EXPIRED:
       case TF_CB_EXPIRED_INET:
          // emit a warning so user has a record of the license being lost; 
          // also indicate the approximate cause of loss and whether we are
          // going to attempt to re-acquire
          LOG_WARNING_MESSAGE(std::string("Failed to renew license lease") +
             (status == TF_CB_EXPIRED_INET ? 
                 " (network connectivity)." : "")  +
             (retrySeconds_ > 0 ?  
                 " Retrying every " + 
                 safe_convert::numberToString(retrySeconds_) +
                  " seconds." :
                 " Not retrying."));

          // let the client know that the license has expired
          notifyExpired((status == TF_CB_EXPIRED_INET) ? core::activation::LicError::INET :
                                                         core::activation::LicError::NO_FREE_LEASES);

          // begin attempting to re-acquire the lease (no-op if retries are
          // disabled)
          setRetryTimer(true /* reset retry counter */);
          break;

       case TF_CB_LEASE_DROPPED:
          // called when lease has been dropped by the license server
          notifyExpired(core::activation::LicError::LEASE_DROPPED);
          break;

       case TF_CB_LEASE_DROPPED_SLEEP:
          // called when lease has been dropped because the device went to sleep
          notifyExpired(core::activation::LicError::LEASE_DROPPED_SLEEP);
          break;

       case TF_CB_LEASE_REGAINED:
          // called when lease has automatically been renewed
          notifyActivated();
          break;

       case TF_CB_FEATURES_CHANGED:
       default:
          // we don't currently support swapping features on the fly, so warn
          // if we get this or any other message
          LOG_WARNING_MESSAGE("Unhandled lease callback status: " + 
                safe_convert::numberToString(status));
    }
}

HRESULT ActivationContextRemote::getFeatureValue(const PLATFORM_CHAR* name,
                                                 PLATFORM_CHAR* buffer,
                                                 int bufSize)
{
   return ::TF_GetFeatureValue(handle(), name, buffer, bufSize);
}

std::string ActivationContextRemote::getProductKey()
{
   return "<floating>";
}

void ActivationContextRemote::signalHandler(
      const boost::system::error_code error, int /*signal*/)
{
   if (error) 
   {
      LOG_ERROR(Error(error, ERROR_LOCATION));
      return;
   }

   // cancel any pending lease retries
   timer_.cancel();

   // all the signals associated with this handler indicate that we should drop
   // the lease immediately, so do so if we acquired it successfully
   if (haveLease_) 
   {
      HRESULT hr = ::TF_DropLease(handle());
      if (hr != TF_OK)
      {
         reportError("releasing license lease", hr);
      }
   }
}

int ActivationContextRemote::saveServer(const std::string& server)
{
   unsigned short port = LICENSE_MANAGER_DEFAULT_PORT;
   uint32_t flags = licensingMode();
   PLATFORM_STR hostStr;

   boost::regex uuid("\\d{8}-\\d{4}-\\d{4}-\\d{4}-\\d{12}");
   if (boost::regex_match(server, uuid))
   {
      // If a UUID is passed as the remote server, presume it to be a LicenseChest hosted TFS
      // instance.
      hostStr = utf8ToPlatform("floating.wyday.com/?server=" + server);
      port = 443;
   }
   else if (server.size() > 0)
   {
      std::vector<std::string> host = core::algorithm::split(server, ":");
      if (host[0] == "https")
      {
         // Normally, the server should be specified using only its name. However, it needs to be
         // possible to specify an HTTPS connection to a non-default HTTPS port, which is done by
         // using a server specification like:
         // https://servername:1234/
         flags |= TF_REQUEST_OVER_HTTPS;  

         // Re-parse with a slash delimiter
         host = core::algorithm::split(server, "/");
         if (host.size() > 2)
         {
            // The hostname is now the 3rd segment, which is further split into server:port.
            host = core::algorithm::split(host[2], ":");
         }

         // Default to port 443 for HTTPS connections
         port = 443;
      }
      if (host.size() > 1)
      {
         // If a port was supplied, use it directly.
         port = safe_convert::stringTo<unsigned short>(host[1], port);
      }
      hostStr = utf8ToPlatform(host[0]);
   }

   if (port == 443)
   {
      // If connecting over port 443, presume that we're using HTTPS. This allows the license server
      // to run behind proxies (etc).
      flags |= TF_REQUEST_OVER_HTTPS;
   }

   HRESULT hr = TF_OK;
   if (server.empty())
   {
      // indicate that we are clearing the server; there is no way to actually clear the value from
      // the ::TF API since it only accepts valid, non-empty values (as of TurboFloat 4.1)
      verifyConfig().setLicenseMode(kLicenseModeLocal);
   }
   else
   {
      // signal that we have configured floating licensing
      hr = ::TF_SaveServer(handle(), hostStr.c_str(), port, flags);
      verifyConfig().setLicenseMode(kLicenseModeRemote);
   }

   if (hr != TF_OK)
   {
      reportFailed("saving licensing server", hr);
      return EXIT_FAILURE;
   }
   result().reportSuccess();
   return EXIT_SUCCESS;
}

int ActivationContextRemote::acquireLease(unsigned retrySeconds, bool verbose)
{
   // Verbose mode will output notification for every failed retry, not just the first.
   // Intended for use by desktop so it can give more specific status in the waiting
   // for lease dialog (mainly whether "no lease available" or "unable to reach license server").
   verbose_ = verbose;
   HRESULT hr = ::TF_SetLeaseCallbackEx(handle(), leaseCallbackEx, 
         static_cast<void*>(this));
   if (hr != TF_OK)
   {
      reportFailed("setting lease callback", hr);
      return EXIT_FAILURE;
   }

   // remember the number of seconds to wait before retrying
   retrySeconds_ = retrySeconds;

   // Attempt to acquire a lease for the first time. This can fail for a variety
   // of reasons; if the reasons appear to be transient, we will keep
   // retrying.
   hr = ::TF_RequestLease(handle());
   if (hr == TF_E_INET           || // couldn't connect to license server
       hr == TF_E_INET_TIMEOUT   || // timeout connecting to license server
       hr == TF_E_NO_FREE_LEASES)   // no license leases available from server
   {
      // report the error one time; we won't keep re-reporting as we retry
      reportError("acquiring initial lease on license", hr);

      // tell client that license is expired and begin retrying if specified
      notifyExpired(getLicenseError(hr).licError);
      setRetryTimer(true /* reset retry counter */);
   }
   else if (hr != TF_OK)
   {
      reportFailed("acquiring license lease", hr);
      return EXIT_FAILURE;
   }
   else 
   {
      // report to client that we've activated
      notifyActivated();
   }

   // ask the OS to notify us via SIGHUP when the main server process dies;
   // this lets us know to release the lease
   setDeathSignal();

   // establish handler for signals
#ifdef _WIN32
   boost::asio::signal_set signals(service_, SIGINT, SIGTERM);

   // caller signals when we should release license via a named event; watch for
   // it to be signaled and raise SIGTERM when it is
   if (!options().leaseToken().empty())
   {
      std::thread releaseSignal([](std::string leaseToken) {
         HANDLE hReleaseEvent = ::OpenEventA(SYNCHRONIZE, FALSE, leaseToken.c_str());
         if (hReleaseEvent)
         {
            ::WaitForSingleObject(hReleaseEvent, INFINITE);
            ::CloseHandle(hReleaseEvent);
            std::raise(SIGTERM);
         }
         return 0;
      }, options().leaseToken());
      releaseSignal.detach();
   }

#else
   boost::asio::signal_set signals(service_, SIGINT, SIGTERM, SIGHUP);
#endif

   // begin listening for signals
   signals.async_wait(boost::bind(&ActivationContextRemote::signalHandler, 
            this, _1, _2));
   
   // let the ioservice's event loop run 
   service_.run();

   // clean up memory used by turbofloat
   cleanupTFMemory();

   return EXIT_SUCCESS;
}

int ActivationContextRemote::status()
{
   // Note: status command is text-only, it does not output JSON

   // No work to do if we haven't configured a license server
   printField("License-Engine", licenseEngineVersion());
   std::string licenseMode = verifyConfig().licenseMode();
   if (licenseMode == kLicenseModeLocal)
   {
      // Floating license not configured; ignore saved server
      printField("License-Server", "None");
      return EXIT_SUCCESS;
   }
   else if (licenseMode == kLicenseModeUnknown)
   {
      // We don't know what mode we're in, so check the saved server.
      if (getSavedServer().empty())
      {
         // No server saved
         printField("License-Server", "None");
         return EXIT_SUCCESS;
      }
      else
      {
         // There is a server saved. This is probably from a previous release of the license
         // manager, since we now set the license mode to Floating when a server is saved. Attempt
         // to set the mode for future calls; this can fail since "status" can be run unprivileged.
         verifyConfig().setLicenseMode(kLicenseModeRemote);
      }
   }

   HRESULT hr = ::TF_SetLeaseCallbackEx(handle(), leaseCallbackEx,
         static_cast<void*>(this));
   if (hr != TF_OK)
   {
      reportError("setting lease callback", hr);
      return EXIT_FAILURE;
   }
   hr = ::TF_RequestLease(handle());
   if (hr != TF_OK)
   {
      reportError("obtaining lease", hr);
   }

   printField("License-Server", getSavedServer());
   printField("Lease", hr == TF_OK ? "Active" : "Inactive");
   if (hr == TF_OK)
   {
      printLicenseFields();
   }
   std::cout << std::endl;

   // drop the temporary lease, if we acquired it
   if (hr == TF_OK)
   {
      hr = ::TF_DropLease(handle());
      if (hr != TF_OK)
      {
         reportError("releasing license lease", hr);
      }
   }

   // clean up memory used by turbofloat
   cleanupTFMemory();

   return EXIT_SUCCESS;
}

int ActivationContextRemote::dispatchCommand(const std::string& command,
      const std::string& argument)
{
   // dispatch command
   if (command == "license-server")
   {
      if (verifyArgumentProvided("server", command, argument))
      {
         return saveServer(argument);
      }
      else
      {
         return EXIT_FAILURE;
      }
   }
   else if (command == "clear-license-server")
   {
      return saveServer("");
   }
   else if (command == "acquire-lease" || command == "acquire-lease-verbose")
   {
      // default behavior is to attempt to acquire the lease every 10 seconds
      // if we don't have it
      unsigned retrySeconds = 10;

      // see if user specified a different behavior -- any number of seconds
      // can be specified, or 0 to disable retry altogether
      if (!argument.empty())
      {
         retrySeconds = safe_convert::stringTo<unsigned>(
               argument, retrySeconds);
      }
      return acquireLease(retrySeconds, command == "acquire-lease-verbose");
   }
   else if (command == "status")
   {
      return status();
   }
   else if (command == "deactivate")
   {
      std::string msg =  "The 'deactivate' command cannot be used in combination "
                         "with a floating license server. If you wish to deactivate "
                         "a traditional license, use the clear-license-server "
                         "command first.";
      reportFailed("deactivate", core::activation::LicError::FAIL, msg);
      return EXIT_FAILURE;
   }
   else if (command == "status-remote")
   {
      reportStatus();
      return EXIT_SUCCESS;
   }   

   // invalid command (should never happen as we test for valid commands 
   // prior to dispatching)
   std::stringstream msg;
   msg << "Unknown command '" << command << "'.";
   reportFailed("license-manager", core::activation::LicError::FAIL, msg.str());
   return EXIT_FAILURE;
}

void ActivationContextRemote::reportStatus()
{
   if (options().quiet())
      return;

   // don't grab another lease; this is intended to be invoked for informational purposes
   // from a client that is currently operating with an active lease
   std::string server = getSavedServer();

   std::string licenseMode = verifyConfig().licenseMode();
   if (licenseMode == kLicenseModeLocal)
   {
      // ignore saved server if floating-license not configured
      server.clear();
   }
   else if (licenseMode == kLicenseModeUnknown && !server.empty())
   {
      // There is a server saved. This is probably from a previous release of the license
      // manager, since we now set the license mode to Floating when a server is saved. Attempt
      // to set the mode for future calls; this can fail since "status-remote" can be run unprivileged.
      verifyConfig().setLicenseMode(kLicenseModeRemote);
   }

   std::string status = server.empty() ? "<unknown>" : "activated";
   if (server.empty())
      server = "<unknown>";

   if (result().getOutputFormat() == OutputFormat::JSON)
   {
      json::Object statusJson;
      statusJson["license-server"] = server;
      statusJson["status"] = status;
      result().appendSuccess(&statusJson);
      result().emitJson(statusJson);
   }
   else
   {
      std::cout << std::endl;
      printField("License-Server", server);
      printField("Status", status);
      std::cout << std::endl;
   }
}

HRESULT ActivationContextRemote::trialDays(uint32_t* pDaysRemaining)
{
   // no trials in floating licensing mode
   if (pDaysRemaining != nullptr)
   {
      *pDaysRemaining = 0;
   }
   return TF_OK;
}

std::string ActivationContextRemote::trialType()
{
   return "";
}

bool ActivationContextRemote::hasTrial()
{
   return false;
}

double ActivationContextRemote::expirationTime()
{
   return expirationTimeFromField();
}

bool ActivationContextRemote::hasProductKey()
{
   return true;
}

std::string ActivationContextRemote::licenseEngineVersion()
{
   // Determine the version of TurboFloat in use. 
   uint32_t major = 0, minor = 0, build = 0, revision = 0;
   ::TF_GetVersion(&major, &minor, &build, &revision);
   std::ostringstream oss;
   oss << major << "." << minor << "." << build << "." << revision;
   return oss.str();
}

} // namespace rstudio
} // namespace activation

