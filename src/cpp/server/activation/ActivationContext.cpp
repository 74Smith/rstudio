/*
 * ActivationContext.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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

#include <boost/format.hpp>

#include <core/DateTime.hpp>
#include <core/FilePath.hpp>
#include <core/StringUtils.hpp>
#include <core/json/Json.hpp>
#include <core/system/PosixSystem.hpp>

#include "ActivationOptions.hpp"
#include "ActivationVerifyConfig.hpp"
#include "ActivationMessage.hpp"

// These values correspond to TA_OK/TA_FAIL and TF_OK/TF_FAIL
#define LIC_OK   ((HRESULT)0L)
#define LIC_FAIL ((HRESULT)1L)

using namespace rstudio::core;

namespace rstudio {
namespace activation {
namespace {

bool hasCommand(const char **commands, const std::string& command)
{
   for (unsigned i = 0; commands[i] != NULL; i++) 
   {
      if (command == commands[i])
         return true;
   }
   return false;
}

} // anonymous namespace

ActivationContext::~ActivationContext()
{
}

bool ActivationContext::loadData(const core::FilePath& dataDir)
{
   // read PDets file (product-specific licensing data)
   std::string path = dataDir.childPath("license-manager.conf").absolutePath();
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

int ActivationContext::reportError(const std::string& action, HRESULT hr)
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

std::string ActivationContext::getLicenseField(const std::string& name,
                                               const std::string& defaultValue)
{
   int bufferSize = getFeatureValue(name.c_str(), NULL, 0);
   std::vector<char> buffer(bufferSize);
   HRESULT hr = getFeatureValue(name.c_str(), &(buffer[0]), buffer.size());
   if (hr == LIC_OK)
   {
      return std::string(buffer.begin(), buffer.end());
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

double ActivationContext::expirationTime()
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

void ActivationContext::reportActivatedStatus()
{
   if (options().quiet())
      return;

   std::cout << std::endl;
   printField("Status", computeActivatedStatus());
   printField("Product-Key", getProductKey());
   printLicenseFields();
   printField("Expiration", getLicenseField("expiration"));
   std::cout << std::endl;
}

void ActivationContext::printLicenseFields()
{
   maybePrintLicenseField("Edition");
   maybePrintLicenseField("Cores");
   maybePrintLicenseField("Connections");
   maybePrintLicenseField("Custom1");
   maybePrintLicenseField("Custom2");
   maybePrintLicenseField("Custom3");
   maybePrintLicenseField("Users");
   maybePrintLicenseField("User-Activity-Days");
   maybePrintLicenseField("Shiny-Users");
}

json::Object ActivationContext::buildActivatedStatus()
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
   maybeAddLicenseField("user-activity-days", &statusJson);
   maybeAddLicenseField("shiny-users", &statusJson);
   statusJson["expiration"] = expirationTime();
   return statusJson;
}

bool ActivationContext::verifyArgumentProvided(const std::string& name, 
         const std::string& command, const std::string& argument)
{
   if (argument.empty())
   {
      std::cerr << "'" << name << "' argument required for " << command 
                << " command" << std::endl;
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
   if (core::system::effectiveUserIsRoot())
   {
      if (offline)
         verifyConfig().update("", true);
      else
         verifyConfig().update(options().proxy(), false);
   }
}

bool ActivationContext::emitSignedJson(const core::json::Object& json)
{
   // serialize the json into a message
   std::ostringstream ostr;
   json::write(json, ostr);
   std::string message = ostr.str();

   // get the message signature
   std::string signature;
   Error error = sig(message, &signature);
   if (error)
   {
      std::cerr << "Licensing error: " + error.summary() << std::endl;
      return false;
   }

   // write the message signature and message
   std::cout << signature << std::endl;
   std::cout << message << std::endl;
   return true;
}

boost::shared_ptr<ActivationContext> ActivationContext::createContext(
      const std::string& command)
{
   // the "status" command is special because it can apply both to local and
   // remote licenses; we need to guess which one it is.
   if (command == "status")
   {
      // check to see if we're configured to connect to a licensing server
      boost::shared_ptr<ActivationContext> pRemoteCtx(
            new ActivationContextRemote());
      if (boost::static_pointer_cast<ActivationContextRemote>
            (pRemoteCtx)->hasSavedServer())
      {
         // we have a saved server, get floating license status
         return pRemoteCtx;
      }
      else
      {
         // no saved server, use local licensing status
         return boost::shared_ptr<ActivationContext>(
               new ActivationContextLocal());
      }
   }
   if (hasCommand(ActivationContextLocal::s_supportedCommands, command))
      return boost::shared_ptr<ActivationContext>(new ActivationContextLocal());
   else if (hasCommand(ActivationContextRemote::s_supportedCommands, command))
      return boost::shared_ptr<ActivationContext>(new ActivationContextRemote());
   return boost::shared_ptr<ActivationContext>();
}

} // namespace rstudio
} // namespace activation


