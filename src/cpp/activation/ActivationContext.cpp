/*
 * ActivationContext.cpp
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

#include "ActivationContext.hpp"
#include "ActivationContextLocal.hpp"
#include "ActivationContextRemote.hpp"
#include "ActivationContextFile.hpp"

#include <boost/format.hpp>

#include <core/DateTime.hpp>
#include <core/activation/ActivationMessage.hpp>
#include <core/system/System.hpp>
#include <core/json/JsonRpc.hpp>

#include "ActivationOptions.hpp"
#include "ActivationVerifyConfig.hpp"
#include "ActivationResult.hpp"

// These values correspond to TA_OK/TA_FAIL and TF_OK/TF_FAIL
#define LIC_OK   ((HRESULT)0L)
#define LIC_FAIL ((HRESULT)1L)

using namespace rstudio::core;

namespace rstudio {
namespace activation {
namespace {

bool hasCommand(const char **commands, const std::string& command)
{
   for (unsigned i = 0; commands[i] != nullptr; i++)
   {
      if (command == commands[i])
         return true;
   }
   return false;
}

} // anonymous namespace

ActivationContext::~ActivationContext() = default;

bool ActivationContext::loadData(const core::FilePath& dataDir)
{
   // read PDets file (product-specific licensing data)
   std::string path = dataDir.completeChildPath("license-manager.conf").getAbsolutePathNative();
   HRESULT hr = pdetsFromPath(path.c_str());
   if (hr != LIC_OK)
   {
      reportError("loading data", hr);
      return false;
   }
   else
   {
      // save handle
      handle_ = obtainHandle();
      return true;
   }
}

uint32_t ActivationContext::handle()
{
   return handle_;
}

void ActivationContext::reportError(const std::string& action, HRESULT hr) const
{
   core::activation::LicenseError error = getLicenseError(hr);
   reportError(action, error.licError, error.message);
}

void ActivationContext::reportError(const std::string& action,
                                    core::activation::LicError licError,
                                    const std::string& message) const
{
   activation::result().reportError(action, licError, message);
}

void ActivationContext::reportFailed(const std::string& action, HRESULT hr) const
{
   core::activation::LicenseError error = getLicenseError(hr);
   reportFailed(action, error.licError, error.message);
}

void ActivationContext::reportFailed(const std::string& action,
                                    core::activation::LicError licError,
                                    const std::string& message) const
{
   activation::result().reportFailed(action, licError, message);
}

std::string ActivationContext::getLicenseField(const std::string& name,
                                               const std::string& defaultValue)
{
   PLATFORM_STR featureName(utf8ToPlatform(name));

   int bufferSize = getFeatureValue(featureName.c_str(), nullptr, 0);
   std::vector<PLATFORM_CHAR> buffer(bufferSize);
   HRESULT hr = getFeatureValue(featureName.c_str(),
                                &(buffer[0]),
                                gsl::narrow_cast<int>(buffer.size()));
   if (hr == LIC_OK)
   {
      PLATFORM_STR result(buffer.begin(), buffer.end() - 1);
      return platformToUtf8(result);
   }
   else if (hr == LIC_FAIL)
   {
      return defaultValue;
   }
   else
   {
      reportError("reading license field '" + name + "'", hr);
      return defaultValue;
   }
}

double ActivationContext::expirationTimeFromField()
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
      dateStream >> expirationDateTime;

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

void ActivationContext::maybePrintLicenseField(const std::string& name)
{
   std::string value = getLicenseField(string_utils::toLower(name));
   if (!value.empty())
      printField(name, value);
}

void ActivationContext::maybeAddLicenseField(const std::string& name,
      json::Object* pStatusJson)
{
   std::string value = getLicenseField(string_utils::toLower(name));
   if (!value.empty())
      (*pStatusJson)[name] = value;
}

// determine whether "activated" is actually expired based on
// the current expiration date
std::string ActivationContext::computeActivatedStatus(bool toLower)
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

int ActivationContext::computeDaysLeft()
{
   std::time_t msLeft =
         gsl::narrow_cast<std::time_t>(expirationTime() - date_time::millisecondsSinceEpoch());

   // special case when we're exactly expired
   if (msLeft == 0)
      return 0;

   // integer division returns the floor of the result; tweak a little to get
   // the ceiling
   int result = static_cast<int>(1 + ((msLeft - 1) / (1000 * 60 * 60 * 24)));

   if (result < 0)
   {
      // don't indicate a negative number of days left
      return 0;
   }

   return result;
}

void ActivationContext::reportActivatedStatus(bool sign, bool connectivityIssue)
{
   if (options().quiet())
      return;

   if (result().getOutputFormat() == OutputFormat::JSON)
   {
      json::Object json = buildActivatedStatus();
      json["connection-problem"] = connectivityIssue;
      if (sign)
      {
         json["ts"] = date_time::millisecondsSinceEpoch();
         result().emitSignedJson(json);
      }
      else
      {
         result().emitJson(json);
      }
      return;
   }

   std::cout << std::endl;
   printField("Status", computeActivatedStatus());
   printField("Product-Key", getProductKey());
   printField("Has-Key", "Yes");
   printField("Has-Trial", hasTrial() ? "Yes" : "No");
   printLicenseFields();
   printField("Expiration", getLicenseField("expiration"));
   printField("Days-Left", computeDaysLeft());
   printField("License-Engine", licenseEngineVersion());
   printField("License-Scope", verifyConfig().userspace() ? "User" : "System");
   std::cout << std::endl;
}

void ActivationContext::printLicenseFields()
{
   maybePrintLicenseField("Edition");
   maybePrintLicenseField("Tier");
   maybePrintLicenseField("SKU-Year");
   maybePrintLicenseField("Cores");
   maybePrintLicenseField("Connections");
   maybePrintLicenseField("Custom1");
   maybePrintLicenseField("Custom2");
   maybePrintLicenseField("Custom3");
   maybePrintLicenseField("Enable-Launcher");
   maybePrintLicenseField("Users");
   maybePrintLicenseField("Users-Grace");
   maybePrintLicenseField("Sessions");
   maybePrintLicenseField("User-Activity-Days");
   maybePrintLicenseField("Max-Repo-Count");
   maybePrintLicenseField("Shiny-Users");
   maybePrintLicenseField("Allow-APIs");
   maybePrintLicenseField("Current-User-Execution");
   maybePrintLicenseField("Custom-Branding");
   maybePrintLicenseField("Anonymous-Branding");
   maybePrintLicenseField("Anonymous-Servers");
   maybePrintLicenseField("Unrestricted-Servers");
   maybePrintLicenseField("Licensee");
   maybePrintLicenseField("License-File");
}

json::Object ActivationContext::buildActivatedStatus()
{
   json::Object statusJson;
   statusJson["status"] = computeActivatedStatus(true);
   statusJson["product-key"] = getProductKey();
   statusJson["has-key"] = true;
   statusJson["has-trial"] = hasTrial();
   maybeAddLicenseField("edition", &statusJson);
   maybeAddLicenseField("tier", &statusJson);
   maybeAddLicenseField("sku-year", &statusJson);
   maybeAddLicenseField("cores", &statusJson);
   maybeAddLicenseField("connections", &statusJson);
   maybeAddLicenseField("custom1", &statusJson);
   maybeAddLicenseField("custom2", &statusJson);
   maybeAddLicenseField("custom3", &statusJson);
   maybeAddLicenseField("enable-launcher", &statusJson);
   maybeAddLicenseField("users", &statusJson);
   maybeAddLicenseField("users-grace", &statusJson);
   maybeAddLicenseField("sessions", &statusJson);
   maybeAddLicenseField("user-activity-days", &statusJson);
   maybeAddLicenseField("max-repo-count", &statusJson);
   maybeAddLicenseField("shiny-users", &statusJson);
   maybeAddLicenseField("allow-apis", &statusJson);
   maybeAddLicenseField("current-user-execution", &statusJson);
   maybeAddLicenseField("custom-branding", &statusJson);
   maybeAddLicenseField("anonymous-branding", &statusJson);
   maybeAddLicenseField("anonymous-servers", &statusJson);
   maybeAddLicenseField("unrestricted-servers", &statusJson);
   maybeAddLicenseField("license-file", &statusJson);
   maybeAddLicenseField("licensee", &statusJson);
   statusJson["expiration"] = expirationTime();
   statusJson["days-left"] = computeDaysLeft();
   statusJson["license-engine"] = licenseEngineVersion();
   statusJson["license-scope"] = verifyConfig().userspace() ? "user" : "system";
   result().appendSuccess(&statusJson);
   return statusJson;
}

bool ActivationContext::verifyArgumentProvided(const std::string& name,
         const std::string& command, const std::string& argument)
{
   if (argument.empty())
   {
      std::stringstream msg;
      msg << "'" << name << "' argument required for " << command
          << " command";
      reportFailed(command, core::activation::LicError::FAIL, msg.str());
      return false;
   }
   else
   {
      return true;
   }
}

void ActivationContext::updateVerifyConfig(bool offline)
{
   // only do this when we have root (since it requires writing to
   // /etc/rstudio/verify)
   using namespace activation;
   if (effectiveUserHasSufficientPriv())
   {
      if (offline)
         verifyConfig().update("", true);
      else
         verifyConfig().update(options().proxy(), false);
   }
}

boost::shared_ptr<ActivationContext> ActivationContext::createContext(
      const std::string& command)
{
   if (hasCommand(ActivationContextLocal::s_supportedCommands, command))
      return boost::shared_ptr<ActivationContext>(new ActivationContextLocal());
   else if (hasCommand(ActivationContextRemote::s_supportedCommands, command))
      return boost::shared_ptr<ActivationContext>(new ActivationContextRemote());
   else if (hasCommand(ActivationContextFile::s_supportedCommands, command))
      return boost::shared_ptr<ActivationContext>(new ActivationContextFile());
   return boost::shared_ptr<ActivationContext>();
}

json::Object ActivationContext::buildEvaluationStatus()
{
   json::Object statusJson;
   uint32_t daysRemaining = 0;
   trialDays(&daysRemaining);

   bool hasKey = hasProductKey();

   if (!hasKey)
   {
      statusJson["trial-type"] = trialType();
   }
   if (daysRemaining > 0)
   {
      statusJson["status"] = "evaluation";
      statusJson["days-left"] = static_cast<int>(daysRemaining);
   }
   else
   {
      statusJson["status"] = "expired";
      statusJson["has-key"] = hasKey;
      statusJson["has-trial"] = hasTrial();
   }
   statusJson["license-scope"] = verifyConfig().userspace() ? "user" : "system";
   result().appendSuccess(&statusJson);
   maybeAddLicenseField("license-file", &statusJson);
   maybeAddLicenseField("licensee", &statusJson);

   return statusJson;
}

void ActivationContext::reportEvaluationStatus(bool sign, bool connectivityIssue)
{
   if (options().quiet())
      return;

   if (result().getOutputFormat() == OutputFormat::JSON)
   {
      json::Object json = buildEvaluationStatus();
      json["connection-problem"] = connectivityIssue;
      if (sign)
      {
         json["ts"] = date_time::millisecondsSinceEpoch();
         result().emitSignedJson(json);
      }
      else
      {
         result().emitJson(json);
      }
      return;
   }

   uint32_t daysRemaining = 0;
   trialDays(&daysRemaining);

   std::cout << std::endl;
   bool hasKey = hasProductKey();

   // print trial type if we don't have a key
   if (!hasKey)
   {
      printField("Trial-Type", trialType());
   }
   if (daysRemaining > 0)
   {
      printField("Status", "Evaluation");
      printField("Days-Left", daysRemaining);
   }
   else
   {
      printField("Status", "Expired");
      printField("Has-Key", hasKey ? "Yes" : "No");
      printField("Has-Trial", hasTrial() ? "Yes" : "No");
   }
   printField("License-Scope", verifyConfig().userspace() ? "User" : "System");
   printField("License-Engine", licenseEngineVersion());
   maybePrintLicenseField("Licensee");
   maybePrintLicenseField("License-File");
   std::cout << std::endl;
}

void ActivationContext::reportProxyError(const std::string& proxy, 
      core::activation::LicenseError err)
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
   reportError("set proxy", err.licError, msg.str());
}

} // namespace rstudio
} // namespace activation
