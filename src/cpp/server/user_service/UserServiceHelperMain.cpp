/*
 * UserServiceHelperMain.cpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

#include <boost/program_options.hpp>

#include <core/CrashHandler.hpp>
#include <core/DateTime.hpp>
#include <core/FileUtils.hpp>
#include <core/Log.hpp>

#include <server_core/RpcSend.hpp>

#include <core/system/PosixChildProcess.hpp>
#include <core/system/PosixSystem.hpp>

#include <core/json/JsonRpc.hpp>

using namespace rstudio;
using namespace rstudio::core;

FilePath s_executablePath;
static constexpr const char* kUserServiceGenerateTokenEndpoint =
    "/user_service/generate_token";
static constexpr const char* kUserServiceListTokensEndpoint =
    "/user_service/list_tokens";
static constexpr const char* kUserServiceRevokeTokenEndpoint =
    "/user_service/revoke_token";

void printUsage()
{
   std::cout << "Usage: rstudio-server user-service"
             << " <command> [OPTION]" << std::endl;
   std::cout << std::endl;
   std::cout << "A helper tool to manage the Workbench user service"
             << std::endl;
   std::cout << std::endl;
   std::cout << "Commands:" << std::endl;
   std::cout << "  generate-token: Generate a new access token" << std::endl;
   std::cout << "  generate-nss-tokens: Generate authorization tokens for "
                "Workbench NSS" << std::endl;
   std::cout << "  list-tokens: List all access tokens" << std::endl;
   std::cout << "  revoke-token: Revoke an existing access token" << std::endl;
   std::cout << std::endl;
   std::cout << "Run 'rstudio-server user-service COMMAND --help' for more "
                "information on a command."
             << std::endl;
}

int generateTokenCommand(std::vector<std::string>& opts, bool help)
{
   if (help)
   {
      std::cout << "Usage: rstudio-server user-service generate-token "
                   "[OPTIONS] [NAME]"
                << std::endl;
      std::cout << std::endl;
      std::cout << "Generate a new access token" << std::endl;
      std::cout << std::endl;
      std::cout << "Examples:" << std::endl;
      std::cout << "- $ rstudio-server user-service generate-token"
                << std::endl;
      std::cout << "- $ rstudio-server user-service generate-token \"My Token\""
                << std::endl;
      std::cout << "- $ rstudio-server user-service generate-token --duration "
                   "365 \"My Token\""
                << std::endl;
      std::cout << std::endl;
      std::cout << "Options:" << std::endl;
      std::cout << "  --duration=DURATION The duration of the token to "
                   "generate (in days) (default: 365)"
                << std::endl;
      std::cout << "  --no-expiry         Generate a token that never expires"
                << std::endl;
      std::cout << "  --help              Print this help message and exit"
                << std::endl;
      std::cout << std::endl;
      return EXIT_SUCCESS;
   }

   boost::program_options::options_description desc("generate-token options");
   desc.add_options()("duration",
                      boost::program_options::value<int>()->default_value(365),
                      "The duration of the token to generate (in days)")(
       "name",
       boost::program_options::value<std::string>()->default_value(""),
       "The name of the token to generate. Used to identify and revoke the "
       "token.")("no-expiry",
                 "Generate a token that never expires");
   boost::program_options::positional_options_description positionalOptions;
   positionalOptions.add("name", 1);
   boost::program_options::variables_map variables;
   boost::program_options::store(
       boost::program_options::command_line_parser(opts)
           .options(desc)
           .positional(positionalOptions)
           .run(),
       variables);
   boost::program_options::notify(variables);

   int duration = variables["duration"].as<int>();
   if(duration < 0) {
      std::cout << "Auth token duration must not be negative" << std::endl;
      return EXIT_FAILURE;
   }
   if(variables.count("no-expiry"))
   {
      duration = -1;
   }
   std::string name = variables["name"].as<std::string>();

   while (name.empty())
   {
      std::cout << "Enter a descriptive token name (used to identify and "
                   "revoke the token in the future): ";
      std::getline(std::cin, name);
      if (name.empty())
      {
         std::cout << "Token name cannot be empty" << std::endl;
      }
   }

   json::Object requestObject;
   requestObject["name"] = name;
   requestObject["permission"] = "WRITE";
   requestObject["access_level"] = "USER";
   requestObject["duration"] = duration;
   json::Array params;
   params.push_back(requestObject);

   json::JsonRpcResponse response;
   Error error =
       server_core::runRpcSend(FilePath("/usr/lib/rstudio-server/bin/"),
                               kUserServiceGenerateTokenEndpoint,
                               &response,
                               params);

   if (error)
   {
      LOG_ERROR(error);
      std::cout << "Error generating token: " << error.getMessage()
                << std::endl;
      return EXIT_FAILURE;
   }

   error = server_core::rpcResponseToError(response, "Error generating token");
   if (error)
   {
      LOG_ERROR(error);
      std::cout << "Error generating token: " << error.getMessage()
                << std::endl;
      return EXIT_FAILURE;
   }

   std::string token;
   error = response.getField("token", &token);
   if (error)
   {
      LOG_ERROR(error);
      std::cout << "Error generating token: " << error.getMessage()
                << std::endl;
      return EXIT_FAILURE;
   }

   std::cout << std::endl;
   std::cout << "Here's your new token. Copy it now! This is the only time "
                "we'll show it to you. "
             << std::endl;
   std::cout << "------------------------------------" << std::endl;
   std::cout << "| " << token << " |" << std::endl;
   std::cout << "------------------------------------" << std::endl;

   std::cout << "You can revoke this token at any time by running "
                "'rstudio-server user-service revoke-token '"
             << name << "'" << std::endl;
   std::cout << "Treat this token like a password. Do not share it with anyone."
             << std::endl;

   return EXIT_SUCCESS;
}

int listTokensCommand(std::vector<std::string> opts, bool help)
{
   if (help)
   {
      std::cout << "Usage: rstudio-server user-service list-tokens [OPTIONS]"
                << std::endl;
      std::cout << std::endl;
      std::cout << "List all access tokens" << std::endl;
      std::cout << std::endl;
      std::cout << "Options:" << std::endl;
      std::cout << "  --help  Print this help message and exit" << std::endl;
      std::cout << std::endl;
      return EXIT_SUCCESS;
   }

   json::JsonRpcResponse response;
   Error error = server_core::runRpcSend(
       s_executablePath, kUserServiceListTokensEndpoint, &response);
   if (error)
   {
      LOG_ERROR(error);
      std::cout << "Error listing tokens: " << error.getMessage() << std::endl;
      return EXIT_FAILURE;
   }
   error = server_core::rpcResponseToError(response, "Error listing tokens");
   if (error)
   {
      LOG_ERROR(error);
      std::cout << "Error generating tokens: " << error.getMessage()
                << std::endl;
      return EXIT_FAILURE;
   }
   if(!response.hasField("tokens"))
   {
      std::cout << "No tokens found" << std::endl;
      return EXIT_SUCCESS;
   }
   json::Array resultArray;
   error = response.getField("tokens", &resultArray);
   if (error)
   {
      LOG_ERROR(error);
      std::cout << "Error listing tokens: " << error.getMessage() << std::endl;
      return EXIT_FAILURE;
   }

    // Get the longest name
    unsigned int longestName = 0;
    for (const auto& val : resultArray)
    {
        json::Object tokenObj = val.getObject();
        std::string name = tokenObj["name"].getString();
        if (name.length() > longestName)
            longestName = name.length();
    }
    longestName += 2;
    
    unsigned int longestPath = 0;
    for (const auto& val : resultArray)
    {
      json::Object tokenObj = val.getObject();
      if (tokenObj.hasMember("path"))
      {
         std::string path = tokenObj["path"].getString();
         if (path.length() > longestPath)
            longestPath = path.length();
      }
    }

    std::cout << std::endl;
    std::cout << std::setw(longestName) << std::left << "Name" 
              << std::setw(34) << std::left << "Token" 
              << std::setw(22) << std::left << "Created"
              << std::setw(22) << std::left << "Expires" 
              << std::setw(22) << std::left << "Last Used" 
              << std::setw(longestPath) << std::left << "Path"
              << std::endl;

    for (const auto& val : resultArray)
    {
       json::Object tokenObj = val.getObject();
       std::string name = tokenObj["name"].getString();
       std::string token = tokenObj["token"].getString();
       std::string created = tokenObj["created"].getString();
       std::string expires = tokenObj["expires"].getString();
       std::string lastUsed = tokenObj["last_used"].getString();
       std::string path =
           tokenObj.hasMember("path") ? tokenObj["path"].getString() : "";
       std::cout << std::setw(longestName) << std::left << name 
                 << std::setw(34) << std::left << token 
                 << std::setw(22) << std::left << created
                 << std::setw(22) << std::left << expires 
                 << std::setw(22) << std::left << lastUsed 
                 << std::setw(12)  << path 
                 << std::endl;
    }

   return EXIT_SUCCESS;
}

int revokeTokenCommand(std::vector<std::string> opts, bool help)
{
   if (help)
   {
      std::cout
          << "Usage: rstudio-server user-service revoke-token [OPTIONS] NAME"
          << std::endl;
      std::cout << std::endl;
      std::cout << "Revoke an existing access token" << std::endl;
      std::cout << std::endl;
      std::cout << "Options:" << std::endl;
      std::cout << "  --all   Revoke all tokens" << std::endl;
      std::cout << "  --help  Print this help message and exit" << std::endl;
      std::cout << std::endl;
      return EXIT_SUCCESS;
   }

   boost::program_options::options_description desc("revoke-token options");
   desc.add_options()(
       "name",
       boost::program_options::value<std::string>()->default_value(""),
       "The name of the token to revoke")("all", "Revoke all tokens");

   boost::program_options::positional_options_description positionalOptions;
   positionalOptions.add("name", 1);
   boost::program_options::variables_map variables;
   boost::program_options::store(
       boost::program_options::command_line_parser(opts)
           .options(desc)
           .positional(positionalOptions)
           .run(),
       variables);
   boost::program_options::notify(variables);

   std::string name = variables["name"].as<std::string>();
   const auto revokeAll = variables.count("all");

   if (name.empty() && !revokeAll)
   {
      std::cout << "Token name cannot be empty" << std::endl;
      return EXIT_FAILURE;
   }

   json::Array params = json::Array();
   json::Object requestObject;
   if (!revokeAll)
   {
      requestObject["name"] = name;
      params.push_back(requestObject);
   }

   json::JsonRpcResponse response;
   Error error = server_core::runRpcSend(
       s_executablePath, kUserServiceRevokeTokenEndpoint, &response, params);
   if (error)
   {
      LOG_ERROR(error);
      std::cout << "Error revoking token: " << error.getMessage() << std::endl;
      return EXIT_FAILURE;
   }
   error = server_core::rpcResponseToError(response, "Error revoking token");
   if (error)
   {
      LOG_ERROR(error);
      std::cout << "Error revoking token: " << error.getMessage() << std::endl;
      return EXIT_FAILURE;
   }

   if(!response.hasField("revoked"))
   {
      std::cout << "No tokens revoked" << std::endl;
      return EXIT_SUCCESS;
   }
   json::Array revokedTokens;
   error = response.getField("revoked", &revokedTokens);
   if (error)
   {
      LOG_ERROR(error);
      std::cout << "Error revoking token: " << error.getMessage() << std::endl;
      return EXIT_FAILURE;
   }
   std::cout << "Tokens revoked: " << std::endl;
   for (const auto& token : revokedTokens)
   {
      std::cout << "\t" << token.getString() << std::endl;
   }
   return EXIT_SUCCESS;
}

int generateNssTokensCommand(std::vector<std::string> opts, bool help)
{
   if (help)
   {
      std::cout
          << "Usage: rstudio-server user-service generate-nss-tokens [OPTIONS]"
          << std::endl;
      std::cout << std::endl;
      std::cout << "Helper command to generate authorization tokens Workbench NSS" << std::endl;
      std::cout << " Generates an admin auth token and a user auth token for the Workbench" << std::endl;
      std::cout << " NSS. The tokens are installed to /etc/rstudio by default." << std::endl;
      std::cout << std::endl;
      std::cout << "Examples:" << std::endl;
      std::cout << "- $ rstudio-server user-service generate-nss-tokens" << std::endl;
      std::cout << "- $ rstudio-server user-service generate-nss-tokens --directory=/mnt/shared" << std::endl;
      std::cout << std::endl;
      std::cout << "Options:" << std::endl;
      std::cout << "  --exclude-install Don't install the generated tokens" << std::endl;
      std::cout << "  --directory       The directory to install the tokens to" << std::endl;
      std::cout << "  --help            Print this help message and exit" << std::endl;
      std::cout << std::endl;
      return EXIT_SUCCESS;
   }

   boost::program_options::options_description desc("generate-nss-tokens options");
   desc.add_options()(
       "exclude-install", "Don't install the generated tokens")(
       "directory",
       boost::program_options::value<std::string>()->default_value(
           "/etc/rstudio"),
       "The directory to install the tokens to");

   boost::program_options::variables_map variables;
   boost::program_options::store(
       boost::program_options::command_line_parser(opts)
           .options(desc)
           .run(),
       variables);
   boost::program_options::notify(variables);

   const auto excludeInstall = variables.count("exclude-install");
   const auto directory = variables["directory"].as<std::string>();

   json::Array params = json::Array();
   json::Object requestObject;
   requestObject["name"] = "nss-admin";
   requestObject["permission"] = "READ";
   requestObject["access_level"] = "ADMIN";
   requestObject["duration"] = -1;
   requestObject["should_hash"] = false;
   requestObject["is_ephemeral"] = true;
   requestObject["force"] = true;
   params.push_back(requestObject);

   json::JsonRpcResponse response;
   Error error = server_core::runRpcSend(
       s_executablePath, kUserServiceGenerateTokenEndpoint, &response, params);
   if (error)
   {
      LOG_ERROR(error);
      std::cout << "Error generating admin token: " << error.getMessage() << std::endl;
      return EXIT_FAILURE;
   }
   error = server_core::rpcResponseToError(response, "Error generating admin token");
   if (error)
   {
      LOG_ERROR(error);
      std::cout << "Error generating admin token: " << error.getMessage() << std::endl;
      return EXIT_FAILURE;
   }

   std::string adminToken;
   error = response.getField("token", &adminToken);
   if (error)
   {
      LOG_ERROR(error);
      std::cout << "Error generating admin token: " << error.getMessage() << std::endl;
      return EXIT_FAILURE;
   }

   params = json::Array();
   requestObject = json::Object();
   requestObject["name"] = "nss-user";
   requestObject["permission"] = "READ";
   requestObject["access_level"] = "USER";
   requestObject["duration"] = -1;
   requestObject["should_hash"] = false;
   requestObject["is_ephemeral"] = true;
   requestObject["force"] = true;
   params.push_back(requestObject);

   response = json::JsonRpcResponse();
   error = server_core::runRpcSend(
       s_executablePath, kUserServiceGenerateTokenEndpoint, &response, params);
   if (error)
   {
      LOG_ERROR(error);
      std::cout << "Error generating user token: " << error.getMessage() << std::endl;
      return EXIT_FAILURE;
   }
   error = server_core::rpcResponseToError(response, "Error generating user token");
   if (error)
   {
      LOG_ERROR(error);
      std::cout << "Error generating user token: " << error.getMessage() << std::endl;
      return EXIT_FAILURE;
   }

   std::string userToken;
   error = response.getField("token", &userToken);
   if (error)
   {
      LOG_ERROR(error);
      std::cout << "Error generating user token: " << error.getMessage() << std::endl;
      return EXIT_FAILURE;
   }

   if(excludeInstall)
   {
      std::cout << "Here are your new tokens. Copy them now! This is the only time "
                << "we'll show them to you. "
                << std::endl;
      std::cout << "Admin Token" << std::endl;
      std::cout << "------------------------------------" << std::endl;
      std::cout << "| " << adminToken << " |" << std::endl;
      std::cout << "------------------------------------" << std::endl;
      std::cout << "User Token" << std::endl;
      std::cout << "------------------------------------" << std::endl;
      std::cout << "| " << userToken << " |" << std::endl;
      std::cout << "------------------------------------" << std::endl;
      std::cout << std::endl;
      std::cout << "Add these tokens to files. The default locations are:" << std::endl;
      std::cout << "/etc/rstudio/admin-token" << std::endl;
      std::cout << "/etc/rstudio/user-token" << std::endl;
      std::cout << std::endl;
      std::cout << "If another location is used, add the following configuration entries to" << std::endl;
      std::cout << "/etc/rstudio/workbench-nss.conf" << std::endl;
      std::cout << std::endl;
      std::cout << "admin-token-path=<path to admin token file>" << std::endl;
      std::cout << "user-token-path=<path to user token file>" << std::endl;
      std::cout << std::endl;
      std::cout << "The token files should be owned by root," << std::endl;
      std::cout << "and the file permissions for the tokens should be:" << std::endl;
      std::cout << "\tAdmin token: 0600" << std::endl;
      std::cout << "\tUser token: 0644" << std::endl;
   }
   else
   {
      // install the tokens to files in the specified directory
      FilePath adminTokenPath(directory + "/admin-token");
      FilePath userTokenPath(directory + "/user-token");

      // remove file if it exists
      if(adminTokenPath.exists())
      {
         error = adminTokenPath.remove();
         if(error)
         {
            LOG_ERROR(error);
            std::cout << "Error removing existing admin token file: " << error.getMessage() << std::endl;
            return EXIT_FAILURE;
         }
      }
      if(userTokenPath.exists())
      {
         error = userTokenPath.remove();
         if(error)
         {
            LOG_ERROR(error);
            std::cout << "Error removing existing user token file: " << error.getMessage() << std::endl;
            return EXIT_FAILURE;
         }
      }

      error = core::file_utils::writeFile(adminTokenPath, adminToken);
      if(error)
      {
         LOG_ERROR(error);
         std::cout << "Error writing admin token file: " << error.getMessage() << std::endl;
         return EXIT_FAILURE;
      }
      error = core::file_utils::writeFile(userTokenPath, userToken);
      if(error)
      {
         LOG_ERROR(error);
         std::cout << "Error writing user token file: " << error.getMessage() << std::endl;
         return EXIT_FAILURE;
      }

      // set permissions on the files
      adminTokenPath.changeFileMode(core::FileMode::USER_READ_WRITE);
      userTokenPath.changeFileMode(core::FileMode::USER_READ_WRITE_ALL_READ);

      std::cout << "Admin token installed to " << directory << "/admin-token" << std::endl;
      std::cout << "User token installed to " << directory << "/user-token" << std::endl;

      if(directory != "/etc/rstudio")
      {
         std::cout << std::endl;
         std::cout << "Add the following configuration entries to" << std::endl;
         std::cout << "/etc/rstudio/workbench-nss.conf" << std::endl;
         std::cout << std::endl;
         std::cout << "admin-token-path=" << adminTokenPath.getAbsolutePath() << std::endl;
         std::cout << "user-token-path=" << userTokenPath.getAbsolutePath() << std::endl;
         std::cout << std::endl;
      }

   }

   std::cout << "In order to use these tokens, any services that use Workbench NSS must be restarted." << std::endl;
   std::cout << std::endl;

   return EXIT_SUCCESS;
}

int main(int argc, char* const argv[])
{
   try
   {
      // initialize log
      log::setProgramId("workbench-user-service-helper");
      core::system::initializeLog("workbench-user-service-helper",
                                  core::log::LogLevel::WARN);

      // catch unhandled exceptions
      Error error = crash_handler::initialize();
      if (error)
         LOG_ERROR(error);

      if (!core::system::realUserIsRoot())
      {
         return core::system::exitFailure("Command must be run as root",
                                          ERROR_LOCATION);
      }

      // cache executable path
      error = core::system::executablePath(argv[0], &s_executablePath);
      if (error)
      {
         LOG_ERROR_MESSAGE("Cannot determine executable path");
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }

      // read options
      std::string command;
      boost::program_options::options_description global("UserServiceHelper");
      global.add_options()(
          "command",
          boost::program_options::value<std::string>(&command)->default_value(
              ""),
          "The command to run")(
          "subargs",
          boost::program_options::value<std::vector<std::string>>(),
          "Arguments for command")("help", "Print this help message and exit");

      boost::program_options::positional_options_description positionalOptions;
      positionalOptions.add("command", 1);
      positionalOptions.add("subargs", -1);

      boost::program_options::variables_map variables;
      boost::program_options::parsed_options parsed =
          boost::program_options::command_line_parser(argc, argv)
              .options(global)
              .positional(positionalOptions)
              .allow_unregistered()
              .run();
      boost::program_options::store(parsed, variables);
      boost::program_options::notify(variables);

      bool help = variables.count("help");

      auto opts = boost::program_options::collect_unrecognized(
          parsed.options, boost::program_options::include_positional);
      if (!opts.empty())
      {
         opts.erase(opts.begin());
      }

      if (command.empty() && help)
      {
         printUsage();
         return EXIT_SUCCESS;
      }
      else if (command == "generate-token")
      {
         return generateTokenCommand(opts, help);
      }
      else if (command == "list-tokens")
      {
         return listTokensCommand(opts, help);
      }
      else if (command == "revoke-token")
      {
         return revokeTokenCommand(opts, help);
      }
      else if (command == "generate-nss-tokens")
      {
         return generateNssTokensCommand(opts, help);
      }
      else
      {
         LOG_ERROR_MESSAGE("Unknown command: " + command);
         std::cout << "Unknown command: " << command << std::endl;
         std::cout << "Run 'rstudio-server user-service --help' for help."
                   << std::endl;
         return EXIT_FAILURE;
      }
   }
   CATCH_UNEXPECTED_EXCEPTION

   // if we got this far we had an unexpected exception
   return EXIT_FAILURE;
}
