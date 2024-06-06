/*
 * SnowflakeConfig.hpp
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

#ifndef SNOWFLAKE_CONFIG_HPP
#define SNOWFLAKE_CONFIG_HPP

#include <string>

#include <core/ConfigProfile.hpp>
#include <shared_core/FilePath.hpp>

#include "../openid_auth/OAuthUtils.hpp"

using namespace rstudio::server::openid_auth;

namespace rstudio {
namespace server {
namespace snowflake {


struct SnowflakeAccount
{
   std::string accountId;
   OAuthClient client;
   std::string displayName;

   SnowflakeAccount(
      const std::string& accountId = std::string(),
      const std::string& clientId = std::string(),
      const std::string& clientSecret = std::string(),
      const std::string& displayName = std::string())
      : accountId(accountId),
        client(OAuthClient(clientId, clientSecret)),
        displayName(displayName)
   {
      client.issuer = "https://" + accountId + ".snowflakecomputing.com/oauth";
      client.authUrl = client.issuer + "/authorize";
      client.tokenUrl = client.issuer + "/token-request";
      if (displayName.empty())
      {
         // Construct an account display name like "ACCOUNT_NAME" (which will
         // match Snowflake user expectations) from an account identifier of the
         // form <orgname>-<account-name>, when possible.
         const auto& it = accountId.find("-");
         if (it != std::string::npos)
         {
            this->displayName = accountId.substr(it + 1);
            boost::replace_all(this->displayName, "-", "_");
            boost::to_upper(this->displayName);
         }
      }
   }

   core::json::Object toJson() const
   {
      core::json::Object out;
      out["account_id"] = accountId;
      out["client_id"] = client.id;
      out["issuer"] = client.issuer;
      out["auth_url"] = client.authUrl;
      out["token_url"] = client.tokenUrl;
      if (!displayName.empty())
      {
         out["display_name"] = displayName;
      }
      return out;
   }

   bool operator==(const SnowflakeAccount& other) const
   {
      return accountId == other.accountId;
   }
};

struct SnowflakeRole {

   std::string accountId;
   std::string name;
   bool authenticated;

   SnowflakeRole(const std::string& accountId, const std::string& name, bool authenticated = false)
      : accountId(accountId),
        name(name),
       authenticated(authenticated)
   {
   }

   core::json::Object toJson() const
   {
      core::json::Object out;
      out["account_id"] = accountId;
      out["authenticated"] = authenticated;
      out["name"] = name;
      return out;
   }

};

class ConfigErrors
{
 public:
   ConfigErrors() = default;
   ConfigErrors(const core::Error& error) { errors.push_back(error); }
   void addError(const core::Error& error) { errors.push_back(error); }

   explicit operator bool() const { return !errors.empty(); }

   const std::vector<core::Error>& getErrors() const { return errors; }

 private:
   std::vector<core::Error> errors;
};

using SnowflakeAccounts = std::vector<SnowflakeAccount>;

class SnowflakeConfig
{

public:
   SnowflakeConfig();
   ~SnowflakeConfig() = default;

   ConfigErrors load(const core::FilePath& filePath);
   ConfigErrors load(const std::string& configString);
   const SnowflakeAccounts& getAccounts() const;
   void clear();

   core::Error addAccount(SnowflakeAccount account);

private:
   ConfigErrors parseConfig();
   bool validateRequiredParam(const std::string& value,
                              std::string* errorMessage);
   bool exists(const SnowflakeAccount& account) const;

   core::ConfigProfile config_;
   SnowflakeAccounts accounts_;
};

} // namespace snowflake
} // namespace server
} // namespace rstudio

#endif
