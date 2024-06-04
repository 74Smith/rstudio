/*
 * SnowflakeConfig.cpp
 *
 * Copyright (C) 2024 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "SnowflakeConfig.hpp"

using namespace rstudio::core;


namespace rstudio {
namespace server {
namespace snowflake {

static constexpr const char* kNameParam = "name";
static constexpr const char* kAccountParam = "account";
static constexpr const char* kClientIdParam = "client-id";
static constexpr const char* kClientSecretParam = "client-secret";

SnowflakeConfig::SnowflakeConfig()
{
   config_.addSections({{0, std::string()}}); // i.e. no hierarchy.
   config_.addParams(kNameParam,
                     std::string(),
                     kAccountParam,
                     std::string(),
                     kClientIdParam,
                     std::string(),
                     kClientSecretParam,
                     std::string());
   config_.addValidators(
      kAccountParam,
      [this](const std::string& value, std::string* errorMessage)
      { return validateRequiredParam(value, errorMessage); });
   config_.addValidators(
      kClientIdParam,
      [this](const std::string& value, std::string* errorMessage)
      { return validateRequiredParam(value, errorMessage); });
   config_.addValidators(
      kClientSecretParam,
      [this](const std::string& value, std::string* errorMessage)
      { return validateRequiredParam(value, errorMessage); });
}

ConfigErrors SnowflakeConfig::load(const FilePath& filePath)
{
   auto error = config_.load(filePath);
   if (error)
      return ConfigErrors(error);
   return parseConfig();
}

ConfigErrors SnowflakeConfig::load(const std::string& configString)
{
   Error error = config_.parseString(configString);
   if (error)
      return ConfigErrors(error);
   return parseConfig();
}

const SnowflakeAccounts& SnowflakeConfig::getAccounts() const
{
   return accounts_;
}

void SnowflakeConfig::clear()
{
   accounts_.clear();
}

bool SnowflakeConfig::exists(const SnowflakeAccount& account) const
{
   auto it = std::find(accounts_.begin(), accounts_.end(), account);
   return it != accounts_.end();
}

Error SnowflakeConfig::addAccount(SnowflakeAccount account)
{
   if (exists(account))
      return systemError(
         boost::system::errc::protocol_error,
         "Duplicate Snowflake account found in config for account: " +
            account.accountId,
         ERROR_LOCATION);

   accounts_.push_back(account);
   return Success();
}

ConfigErrors SnowflakeConfig::parseConfig()
{
   ConfigErrors errors;
   for (const std::string& name : config_.getLevelNames(0))
   {
      if (name.empty())
         errors.addError(systemError(boost::system::errc::protocol_error,
                           "Section name cannot be empty",
                           ERROR_LOCATION));

      std::vector<ConfigProfile::Level> level = {{0, name}};
      std::string displayName;
      std::string accountId;
      std::string clientId;
      std::string clientSecret;

      Error error = config_.getParam(kNameParam, &displayName, level);
      if (error)
         errors.addError(error);

      error = config_.getParam(kAccountParam, &accountId, level);
      if (error)
         errors.addError(error);

      if (accountId.empty())
         errors.addError(systemError(boost::system::errc::protocol_error,
                           "account param is required",
                           ERROR_LOCATION));

      error = config_.getParam(kClientIdParam, &clientId, level);
      if (error)
         errors.addError(error);

      if (clientId.empty())
         errors.addError(systemError(boost::system::errc::protocol_error,
                           "client-id param is required",
                           ERROR_LOCATION));

      error = config_.getParam(kClientSecretParam, &clientSecret, level);
      if (error)
         errors.addError(error);

      if (clientSecret.empty())
         errors.addError(systemError(boost::system::errc::protocol_error,
                           "client-secret param is required",
                           ERROR_LOCATION));

      auto account = SnowflakeAccount(
         accountId, clientId, clientSecret, displayName);
      error = addAccount(account);
      if (error)
         errors.addError(error);
   }

   return errors;
}

bool SnowflakeConfig::validateRequiredParam(const std::string& value,
                                            std::string* errorMessage)
{
   if (value.empty())
   {
      *errorMessage = "Value cannot be empty";
      return false;
   }
   return true;
}

} // namespace snowflake
} // namespace server
} // namespace rstudio
