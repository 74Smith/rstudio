/*
 * DbOptions.cpp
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

#include "DbOptions.hpp"

#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>
#include <core/system/Environment.hpp>
#include <core/r_util/RVersionsPosix.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace db {

Options& options()
{
   static Options instance;
   return instance;
}
   
ProgramStatus Options::read(int argc, char * const argv[])
{
   if (argc > 2)
   {
      std::string cmd = std::string(argv[1]);
      if (cmd == "generate-api-token")
      {
         return readGenerateApiTokenArgs(argc, argv);
      }
      else if (cmd == "revoke-api-token")
      {
         return readRevokeApiTokenArgs(argc, argv);
      }
      else if (cmd == "list-api-tokens" || cmd == "add-user")
      {
         command_ = cmd;
         return ProgramStatus::run();
      }
   }

   using namespace boost::program_options;
   
   std::string entity;
   options_description db("db");

   db.add_options()
      ("command",
       value<std::string>(&command_),
       "command to run")
      ("entity",
       value<std::string>(&entity)->default_value(""),
       "entity to perform action on, either a user or a node ID")
      ("is-admin",
       value<bool>(&isAdmin_)->default_value(false),
       "when the entity is a user, whether or not the user should be an admin")
      ("role-arns",
       value<std::string>(&awsRoleArnString_)->default_value(""),
       "comma or pipe delimited list of AWS role ARNs to set for a user. This will overwrite Role ARNs provided via SSO, and Role ARNs provided via SSO will overwrite these Role ARNs at login")
      ("force",
       value<bool>(&force_)->default_value(false),
       "whether or not to force the command to run. Can only be used with the lock-user and unlock-user commands")
   ;
   
   // define program options (allow positional specification)
   program_options::OptionsDescription optionsDesc("rserver-db");
   optionsDesc.commandLine.add(db);
   optionsDesc.positionalOptions.add("command", 1);
   optionsDesc.positionalOptions.add("entity", 1);

   // read options
   ProgramStatus status = program_options::read(optionsDesc, argc, argv);
   if (status.exit())
      return status;

   // if the command is 'delete-node', the entity is a node; otherwise, it's a user
   if (!entity.empty() && boost::iequals(command_, "delete-node"))
      nodeId_ = entity;
   else
      user_ = entity;

   // return status
   return ProgramStatus::run();
}

void printGenerateTokenUsage()
{
   std::cout << "Generates a new api access token with privileges based on the token type." << std::endl << std::endl;
   std::cout << "Usage: rstudio-server generate-api-token <token-type> '<token-name>' [<username>] [--read-only] [--duration <num days>]" << std::endl;
   std::cout << "        [--token <api-token-to-use>] [--token-env <env-var-name-to-use-for-token>]" << std::endl;
   std::cout << "        [--token-hash <pre-hashed-token>] [--token-hash-env <env-var-name-to-use-for-token-hash>]" << std::endl << std::endl;
   std::cout << "where: <token-type> is one of: user, admin, super-admin, user-service" << std::endl;
   std::cout << "and: <token-name> is a unique name for this token, to be displayed in list-api-tokens and used in revoke-api-token" << std::endl;
   std::cout << "By default, a new api token is generated for you. The token is a 32 character random string using the base64 character set." << std::endl;
   std::cout << "Use the --token option to provide an api token key to use on the command line, or --token-env to provide the token-key via an environment variable." << std::endl;
   std::cout << "Use the --token-hash or --token-hash-env options to provide a pre-computed hash (i.e. the value stored in the database)" << std::endl;
   std::cout << "Only one of --token, --token-env, --token-hash, or --token-hash-env is allowed." << std::endl;
   std::cout << "Use the --duration option to provide the number of days till the token should expire." << std::endl;
   std::cout << "Use the --read-only option for a token that only allows operations that access data, no system changes." << std::endl;
   std::cout << std::endl;
   std::cout << "Examples:" << std::endl;
   std::cout << "- $ rstudio-server generate-api-token admin 'Sample read only admin token' --read-only" << std::endl;
   std::cout << "- $ rstudio-server generate-api-token user 'For Jack' jackjohnson" << std::endl;
   std::cout << "- $ rstudio-server generate-api-token user 'Also for Jack' jackjohnson --token 'xe9MU4VzZvJM1uM8WDBulvOEd3RRadlM'" << std::endl;
   std::cout << "- $ rstudio-server generate-api-token user-service 'User service token' --duration 365" << std::endl;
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
}

bool printHelpArgs(int argc, char * const argv[])
{
   if (argc < 4)
      return true;
   if (std::string(argv[2]) == "--help")
      return true;
   return false;
}

ProgramStatus Options::readGenerateApiTokenArgs(int argc, char * const argv[])
{
   // The usage message generated by program_options is not good so avoiding that here
   if (printHelpArgs(argc, argv))
   {
      printGenerateTokenUsage();
      return ProgramStatus::exitSuccess();
   }

   using namespace boost::program_options;
   options_description apiTokenArgs("generate-api-token");

   apiTokenArgs.add_options()
      ("command",
       value<std::string>(&command_),
       "generate-api-token")
      ("api-token-type",
       value<std::string>(&apiTokenArgs_.type)->default_value(""),
       "Type of api-token to generate: user, admin, super-admin, or user-service")
      ("username",
       value<std::string>(&user_)->default_value(""),
       "The token owner, required for user tokens")
      ("name",
       value<std::string>(&apiTokenArgs_.name)->default_value(""),
       "The name of the api-token for reference and use in revoke-token")
      ("duration",
       value<int>(&apiTokenArgs_.duration)->default_value(-1),
       "The expiration duration for the token in days - defaults to unlimited")
      ("token",
       value<std::string>(&apiTokenArgs_.token)->default_value(""),
       "Approve the user supplied key to use in api-calls. Only the hash of this value is stored so keep a copy as it cannot be retrieved.")
      ("token-hash",
       value<std::string>(&apiTokenArgs_.tokenHash)->default_value(""),
       "Approve the user supplied key-hash to use in validating api-calls. This value is stored in the database")
      ("token-env",
       value<std::string>(&apiTokenArgs_.tokenEnv)->default_value(""),
       "Like --token but uses the provided environment variable to retrieve the value.")
      ("token-hash-env",
       value<std::string>(&apiTokenArgs_.tokenHashEnv)->default_value(""),
       "Like --token-hash but uses the provided environment variable to retrieve the value.")
      ("read-only",
       value<int>(&apiTokenArgs_.readOnly)->default_value(0)->implicit_value(1),
       "Create an api-token that does not have WRITE permissions.")
   ;

   program_options::OptionsDescription optionsDesc("rserver-db");
   optionsDesc.commandLine.add(apiTokenArgs);
   optionsDesc.positionalOptions.add("command", 1);
   optionsDesc.positionalOptions.add("api-token-type", 1);
   optionsDesc.positionalOptions.add("name", 1);
   optionsDesc.positionalOptions.add("username", 1);

   ProgramStatus status = program_options::read(optionsDesc, argc, argv);
   if (status.exit())
      return status;

   if (apiTokenArgs_.readOnly == 0)
      apiTokenArgs_.permission = "WRITE";
   else
      apiTokenArgs_.permission = "READ";

   const std::string& tokenType = apiTokenArgs_.type;

   if (tokenType == "user" && user_.empty())
   {
      LOG_ERROR_MESSAGE("Must provide '--username username' for a user-specific api-token");
      return ProgramStatus::exitFailure();
   }

   return ProgramStatus::run();
}

ProgramStatus Options::readRevokeApiTokenArgs(int argc, char * const argv[])
{
   command_ = "revoke-api-token";
   return ProgramStatus::run();
}


} // namespace launcher
} // namespace rstudio
