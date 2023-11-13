/*
 * DbMain.cpp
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


#include <boost/date_time/c_local_time_adjustor.hpp>
#include <boost/regex.hpp>

#include <core/CrashHandler.hpp>
#include <core/DateTime.hpp>
#include <core/Log.hpp>
#include <core/ProgramStatus.hpp>
#include <core/feature_gating/TierFeatures.hpp>

#include <core/system/PosixChildProcess.hpp>
#include <core/system/PosixSystem.hpp>

#include <server_core/RpcSend.hpp>
#include <server_core/ServerDatabase.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/system/User.hpp>

#include <core/json/JsonRpc.hpp>

#include "DbOptions.hpp"

using namespace rstudio;
using namespace rstudio::core;

FilePath s_executablePath;

namespace
{
bool handleLicenseRestrictedOutput(const Error& error)
{
   if (error.getCode() == core::gatekeeper::errc::InvalidLicense)
   {
      std::string description = error.getProperty("description");
      if (!description.empty())
      {
         std::cout << description << std::endl;
         return true;
      }
   }

   return false;
}
} // anonymous namespace

Error userExists(const std::string& username)
{
   core::system::User user;
   Error error = core::system::User::getUserFromIdentifier(username, user);
   if (error)
   {
      error.addOrUpdateProperty("description", "User account does not exist");
   }

   return error;
}

Error listUsers()
{
   json::JsonRpcResponse response;
   Error error = server_core::runRpcSend(s_executablePath, "/all-users", &response);
   if (error)
      return error;

   std::cout << std::setw(30) << std::left << "Username"
             << std::setw(10) << std::left << "Status"
             << std::setw(10) << std::left << "Admin" << std::endl;

   json::Value result = response.result();
   json::Array resultArray = result.getArray();
   for (const auto& val : resultArray)
   {
      json::Object userObj = val.getObject();
      std::string username = userObj["username"].getString();
      std::string status = userObj["status"].getString();
      bool admin = userObj["isAdmin"].getBool();
      std::string isAdminStr = admin ? "true" : "false";

      std::cout << std::setw(30) << std::left << username
                << std::setw(10) << std::left << status
                << std::setw(10) << std::left << isAdminStr << std::endl;
   }

   return Success();
}

Error addUser(const std::string& user, bool isAdmin)
{
   Error error = userExists(user);
   if (error)
      return error;

   json::Array params;
   params.push_back(user);
   params.push_back(isAdmin);

   json::JsonRpcResponse response;
   error = server_core::runRpcSend(s_executablePath, "/add-user", &response, params);
   if (error)
      return error;

   json::Value result = response.result();
   if (result.isObject())
   {
      json::Object obj = result.getObject();
      if (obj.hasMember("error"))
      {
         std::string errMsg = obj["error"].getString();
         return systemError(boost::system::errc::operation_canceled,
                            "Error adding user: " + errMsg,
                            ERROR_LOCATION);
      }
   }

   std::cout << "User added" << std::endl;
   return Success();
}

Error lockUser(const std::string& user, bool force)
{
   // note - we do not check for existence of user here
   // this allows admins to lock users that no longer exist

   json::Array params;
   params.push_back(user);
   params.push_back(force);

   json::JsonRpcResponse response;
   Error error = server_core::runRpcSend(s_executablePath, "/lock-user", &response, params);
   if (error)
      return error;

   json::Value result = response.result();
   if (result.isObject())
   {
      json::Object obj = result.getObject();
      if (obj.hasMember("error"))
      {
         std::string errMsg = obj["error"].getString();
         return systemError(boost::system::errc::operation_canceled,
                            "Error locking user: " + errMsg,
                            ERROR_LOCATION);
      }
   }

   std::cout << "User locked" << std::endl;
   return Success();
}

Error unlockUser(const std::string& user, bool force)
{
   Error error = userExists(user);
   if (error)
      return error;

   json::Array params;
   params.push_back(user);
   params.push_back(force);

   json::JsonRpcResponse response;
   error = server_core::runRpcSend(s_executablePath, "/unlock-user", &response, params);
   if (error)
      return error;

   json::Value result = response.result();
   if (result.isObject())
   {
      json::Object obj = result.getObject();
      if (obj.hasMember("error"))
      {
         std::string errMsg = obj["error"].getString();
         return systemError(boost::system::errc::operation_canceled,
                            "Error unlocking user: " + errMsg,
                            ERROR_LOCATION);
      }
   }

   std::cout << "User unlocked" << std::endl;
   return Success();
}

Error setAdmin(const std::string& user, bool isAdmin)
{
   Error error = userExists(user);
   if (error)
      return error;

   json::Array params;
   params.push_back(user);
   params.push_back(isAdmin);

   json::JsonRpcResponse response;
   error = server_core::runRpcSend(s_executablePath, "/set-admin", &response, params);
   if (error)
      return error;

   json::Value result = response.result();
   if (result.isObject())
   {
      json::Object obj = result.getObject();
      if (obj.hasMember("error"))
      {
         std::string errMsg = obj["error"].getString();
         return systemError(boost::system::errc::operation_canceled,
                            "Error setting admin property for user: " + errMsg,
                            ERROR_LOCATION);
      }
   }

   std::cout << "Admin property updated" << std::endl;
   return Success();
}

Error stopNode()
{
   json::JsonRpcResponse response;
   Error error = server_core::runRpcSend(s_executablePath, "/stop-node", &response);
   if (error)
      return error;
   
   return Success();
}

Error listNodes()
{
   json::JsonRpcResponse response;
   Error error = server_core::runRpcSend(s_executablePath, "/all-nodes", &response);
   if (error)
      return error;

   size_t padding = 2;

   // first set each width to the length of the title
   size_t idWidth = 2;
   size_t hostWidth = 4;
   size_t ipv4Width = 4;
   size_t portWidth = 4;
   size_t lastSeenWidth = 9;
   size_t statusWidth = 6;

   // This output is formatted to be displayed nicely in the terminal
   // when `rstudio-server list-nodes` is run
   std::cout << "Cluster" << std::endl << "-------" << std::endl;
   std::cout << "Protocol" << std::endl;

   json::Value result = response.result();
   json::Array resultArray = result.getArray();

   // iterate the contents of each column and make any adjustments to the output
   // and set the width to the longest value in that column
   for (const auto& val : resultArray)
   {
      json::Object nodeObj = val.getObject();

      // convert lastSeen from UTC to local time zone
      std::string lastSeen = nodeObj["lastSeen"].getString();
      std::string status = nodeObj["status"].getString();
      if (!lastSeen.empty())
      {
         using namespace boost::posix_time;
         typedef boost::date_time::c_local_adjustor<ptime> local_adj;
         boost::posix_time::ptime utcTime;
         date_time::parseUtcTimeFromFormatString(lastSeen, date_time::kIso8601Format, &utcTime);

         // do not display node as Online if we haven't seen it recently
         time_duration duration(second_clock::universal_time() - utcTime);
         if (status == "Online" && duration >
             minutes(2 * server_core::database::getNodeCheckinMinutes()))
         {
            nodeObj["status"] = "Missed check-in";
         }

         nodeObj["lastSeen"] =
            boost::posix_time::to_simple_string(local_adj::utc_to_local(utcTime));
      }

      if (nodeObj["id"].getString().size() > idWidth)
         idWidth = nodeObj["id"].getString().size();
      if (nodeObj["host"].getString().size() > hostWidth)
         hostWidth = nodeObj["host"].getString().size();
      if (nodeObj["ipv4"].getString().size() > ipv4Width)
         ipv4Width = nodeObj["ipv4"].getString().size();
      if (nodeObj["port"].getString().size() > portWidth)
         portWidth = nodeObj["port"].getString().size();
      if (nodeObj["lastSeen"].getString().size() > lastSeenWidth)
         lastSeenWidth = nodeObj["lastSeen"].getString().size();
      if (nodeObj["status"].getString().size() > statusWidth)
         statusWidth = nodeObj["status"].getString().size();
   }

   for (const auto& val : resultArray)
   {
      json::Object nodeObj = val.getObject();
      // read cluster info from first node
      if (val == *resultArray.begin())
      {
         std::string protocol = nodeObj["protocol"].getString();
         
         std::cout << protocol << std::endl;

         // add node headings
         std::cout << std::endl << "Nodes" << std::endl << "-----" << std::endl;
         std::cout << std::setfill(' ') 
                   << std::setw(idWidth + padding) << std::left << "ID"
                   << std::setw(hostWidth + padding) << std::left << "Host"
                   << std::setw(ipv4Width + padding) << std::left << "IPv4"
                   << std::setw(portWidth + padding) << std::left << "Port"
                   << std::setw(statusWidth + padding) << std::left << "Status"
                   << std::setw(lastSeenWidth + padding) << std::left << "Last Seen"
                   << std::endl;
      }

      std::string id = nodeObj["id"].getString();
      std::string host = nodeObj["host"].getString();
      std::string ipv4 = nodeObj["ipv4"].getString();
      std::string port = nodeObj["port"].getString();
      std::string lastSeen = nodeObj["lastSeen"].getString();
      std::string status = nodeObj["status"].getString();

      std::cout << std::setw(idWidth + padding) << std::left << id
                << std::setw(hostWidth + padding) << std::left << host
                << std::setw(ipv4Width + padding) << std::left << ipv4
                << std::setw(portWidth + padding) << std::left << port
                << std::setw(statusWidth + padding) << std::left << status
                << std::setw(lastSeenWidth + padding) << std::left << lastSeen << std::endl;
   }

   return Success();
}

Error activeSessions()
{
   json::JsonRpcResponse response;
   Error error = server_core::runRpcSend(s_executablePath, "/active-sessions", &response);
   if (error)
      return error;

   std::cout << "Active sessions result:" << std::endl;

   json::Object result = response.result().getObject();

   std::cout << result.writeFormatted() << std::endl;

   return Success();
}

Error nodeStatus()
{
   json::JsonRpcResponse response;
   Error error = server_core::runRpcSend(s_executablePath, "/node-status", &response);
   if (error)
      return error;

   std::cout << "Node status result:" << std::endl;

   json::Object result = response.result().getObject();

   std::cout << result.writeFormatted() << std::endl;

   return Success();
}

Error getAwsRoleArns(const std::string& user) 
{
   Error error = userExists(user);
   if (error)
      return error;

   json::Array params;
   params.push_back(user);

   json::JsonRpcResponse response;
   error = server_core::runRpcSend(s_executablePath, "/aws_roles", &response, params);
   if (error)
   {
      return error;
   }

   // handle error first
   std::string baseError = "Failed to get AWS Role ARNs for user " + user;
   error = server_core::rpcResponseToError(response, baseError);
   if (error)
   {
      if (handleLicenseRestrictedOutput(error))
      {
         return Success();
      }
      return error;
   }

   json::Value result = response.result();
   if (result.isBool())
   {
      bool hasResult = result.getBool();
      if (hasResult)
      {
         std::vector<std::string> roleArns;
         Error error = response.getField("role_arns", &roleArns);

         json::Array roleArnsArray = json::toJsonArray(roleArns);
         roleArnsArray.writeFormatted(std::cout);
         std::cout << std::endl;
      }
      else
      {
         json::Array emptyRoleArnsArray;
         emptyRoleArnsArray.writeFormatted(std::cout);
         std::cout << std::endl;
      }
   }
   else
   {
      std::cout << "An unexpected error occured while getting AWS role ARNs for user: " <<
      user << "." << std::endl;
      response.getRawResponse().writeFormatted(std::cout);
      std::cout << std::endl;
   }

   return Success();
};

bool isEmptyString(const std::string& input)
{
   boost::regex whitespaceOnly("^\\s*$");
   return boost::regex_match(input, whitespaceOnly);
}

json::Array parseAwsRoleArns(const std::string& roleArnString)
{
   std::vector<std::string> res;
   boost::split(res, roleArnString, boost::is_any_of(",|"));
   
   // drop items that are empty
   res.erase(std::remove_if(res.begin(), res.end(), isEmptyString), res.end());

   return json::toJsonArray(res);
}

Error validateAwsRoleArns(const json::Array roleArnArray)
{
   bool foundError = false;
   std::vector<std::string> badArns;

   boost::regex arnCheck("^arn:aws:iam::\\d{12}:role\\/[\\w+=,.@-]{1,64}$");

   for (const auto& val : roleArnArray)
   {
      std::string arn = val.getString();
      bool validArn = boost::regex_match(arn, arnCheck);
      if (!validArn)
      {
         foundError = true;
         badArns.push_back(arn);
      }
   }

   if (foundError)
   {
      return systemError(
         boost::system::errc::invalid_argument,
         "Invalid AWS role ARNs provided. Did not match ARN regex: " + boost::join(badArns, ", "),
         ERROR_LOCATION
      );
   }
   return Success();
}

Error setAwsRoleArns(const std::string& user, const std::string& awsRoles) 
{

   Error error = userExists(user);
   if (error)
   {
      return error;
   }

   json::Array params;
   params.push_back(user);

   json::Array rolesArray = parseAwsRoleArns(awsRoles);
   error = validateAwsRoleArns(rolesArray);
   if (error)
   {
      return error;
   }
   params.push_back(rolesArray);

   json::JsonRpcResponse response;
   error = server_core::runRpcSend(s_executablePath, "/set_aws_roles", &response, params);
   if (error)
   {
      return error;
   }

   // handle error first
   std::string baseError = "Failed to set AWS Role ARNs for user " + user;
   error = server_core::rpcResponseToError(response, baseError);
   if (error)
   {
      if (handleLicenseRestrictedOutput(error))
      {
         return Success();
      }
      return error;
   }

   json::Value result = response.result();
   if (result.isBool())
   {
      if (result.getBool()) {
         std::cout << "AWS Role ARNs Updated" << std::endl;
      }
      else
      {
         return systemError(
            boost::system::errc::operation_canceled,
            "Setting AWS Role ARNs for user " + user + " was unsuccessful", 
            ERROR_LOCATION
         );
      }
   }
   else
   {
      std::cout << "An unexpected error occured while setting AWS Role ARNs for user: " <<
      user << "." << std::endl;
      response.getRawResponse().writeFormatted(std::cout);
      std::cout << std::endl;
   }

   return Success();
};


Error deleteNode(const std::string& nodeId)
{
   json::Array params;
   params.push_back(nodeId);

   json::JsonRpcResponse response;
   Error error = server_core::runRpcSend(s_executablePath, "/delete-node", &response, params);
   if (error)
      return error;

   json::Value result = response.result();
   if (result.isObject())
   {
      json::Object obj = result.getObject();
      if (obj.hasMember("error"))
      {
         std::string errMsg = obj["error"].getString();
         return systemError(boost::system::errc::operation_canceled,
                            "Failed to delete node " + nodeId + ": " + errMsg,
                            ERROR_LOCATION);
      }
      std::cout << "Node " << nodeId << " deleted." << std::endl;
   }
   else
   {
      std::cout << "An unexpected error occurred while attempting to delete Node "
                << nodeId << "." << std::endl;
      response.getRawResponse().writeFormatted(std::cout);
      std::cout << std::endl;
   }

   return Success();
}

Error resetCluster()
{
   json::JsonRpcResponse response;
   Error error = server_core::runRpcSend(s_executablePath, "/reset-cluster", &response);
   if (error)
      return error;

   json::Value result = response.result();
   if (result.isObject())
   {
      json::Object obj = result.getObject();
      std::string keyHash = obj["keyHash"].getString();
      std::string protocol = obj["protocol"].getString();

      if (keyHash.empty() && protocol.empty())
         std::cout << "Cluster has been reset." << std::endl;
      else
         std::cerr << "An unknown error occurred, and the cluster was not reset."
                      "All other nodes should be offline when running this command." << std::endl;
   }

   return Success();
}

int main(int argc, char * const argv[])
{
   try
   {
      // initialize log
      log::setProgramId("rserver-db");
      core::system::initializeLog("rserver-db", core::log::LogLevel::WARN);

      // catch unhandled exceptions
      Error error = crash_handler::initialize();
      if (error)
         LOG_ERROR(error);

      if (!core::system::realUserIsRoot())
      {
         // we require root privilege to ensure database users are not modified by someone
         // that has insufficient privilege
         return core::system::exitFailure("Command must be run as root", ERROR_LOCATION);
      }

      // read options
      db::Options& options = db::options();
      ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode();

      // cache executable path
      error = core::system::executablePath(argv[0], &s_executablePath);
      if (error)
      {
         LOG_ERROR_MESSAGE("Cannot determine executable path");
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }

      // perform command
      if (options.command() == "list-users")
      {
         Error error = listUsers();
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "active-sessions")
      {
         Error error = activeSessions();
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "add-user")
      {
         Error error = addUser(options.user(), options.isAdmin());
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "set-admin")
      {
         Error error = setAdmin(options.user(), options.isAdmin());
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "lock-user")
      {
         Error error = lockUser(options.user(), options.force());
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "unlock-user")
      {
         Error error = unlockUser(options.user(), options.force());
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "stop-node")
      {
         Error error = stopNode();
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "list-nodes")
      {
         Error error = listNodes();
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "delete-node")
      {
         Error error = deleteNode(options.node());
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "node-status")
      {
         Error error = nodeStatus();
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "reset-cluster")
      {
         Error error = resetCluster();
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "get-aws-role-arns")
      {
         LOG_DEBUG_MESSAGE("Running get-aws-role-arns for user: '" + options.user() + "'");
         Error error = getAwsRoleArns(options.user());
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "set-aws-role-arns")
      {
         LOG_DEBUG_MESSAGE("Running set-aws-role-arns for user: '" + options.user() + "' with roles: '" + options.awsRoleArns() + "'");
         Error error = setAwsRoleArns(options.user(), options.awsRoleArns());
         if (error) {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "unset-aws-role-arns")
      {
         LOG_DEBUG_MESSAGE("Running unset-aws-role-arns for user: '" + options.user() + "'");
         Error error = setAwsRoleArns(options.user(), "");
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
      else
      {
         LOG_ERROR_MESSAGE("Invalid command: " + options.command());
      }

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE;
}
