/*
 * DbMain.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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

#include <core/CrashHandler.hpp>
#include <core/DateTime.hpp>
#include <core/Log.hpp>
#include <core/ProgramStatus.hpp>

#include <core/system/PosixChildProcess.hpp>
#include <core/system/PosixSystem.hpp>

#include <server_core/ServerDatabase.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/system/User.hpp>

#include <core/json/JsonRpc.hpp>

#include "DbOptions.hpp"

using namespace rstudio;
using namespace rstudio::core;

FilePath s_executablePath;

Error runRpcSend(const std::string& rpcEndpoint,
                 const json::Array& params,
                 json::JsonRpcResponse* pResponse)
{
   // find the rpcsend binary - depending on whether this is a local dev run or
   // an installation run, the path may vary
   FilePath rpcSendPath = s_executablePath.getParent().completeChildPath("rpcsend");
   if (!rpcSendPath.exists())
   {
      rpcSendPath = s_executablePath.getParent().getParent().completeChildPath("rpcsend/rpcsend");
      if (!rpcSendPath.exists())
      {
         return systemError(boost::system::errc::no_such_file_or_directory,
                            "Could not located rpcsend binary",
                            ERROR_LOCATION);
      }
   }

   std::vector<std::string> args;
   args.push_back(rpcEndpoint);
   args.push_back(params.write());

   core::system::ProcessOptions options;
   options.threadSafe = true;
   core::system::SyncChildProcess child(rpcSendPath.getAbsolutePath(), args, options);

   core::system::ProcessResult result;
   Error error = child.run(std::string(), &result);
   if (error)
      return error;

   std::string output;
   if (result.stdOut.empty() && !result.stdErr.empty())
      output = result.stdErr;
   else
      output = result.stdOut;

   if (!json::JsonRpcResponse::parse(output, pResponse))
   {
      return systemError(boost::system::errc::protocol_error,
                         "Call to " + rpcEndpoint + " returned invalid response: " + output,
                         ERROR_LOCATION);
   }

   return Success();
}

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
   Error error = runRpcSend("/all-users", json::Array(), &response);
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
   error = runRpcSend("/add-user", params, &response);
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

Error lockUser(const std::string& user)
{
   // note - we do not check for existence of user here
   // this allows admins to lock users that no longer exist

   json::Array params;
   params.push_back(user);

   json::JsonRpcResponse response;
   Error error = runRpcSend("/lock-user", params, &response);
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

Error unlockUser(const std::string& user)
{
   Error error = userExists(user);
   if (error)
      return error;

   json::Array params;
   params.push_back(user);

   json::JsonRpcResponse response;
   error = runRpcSend("/unlock-user", params, &response);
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
   error = runRpcSend("/set-admin", params, &response);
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
   Error error = runRpcSend("/stop-node", json::Array(), &response);
   if (error)
      return error;
   
   return Success();
}

Error listNodes()
{
   json::JsonRpcResponse response;
   Error error = runRpcSend("/all-nodes", json::Array(), &response);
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

Error deleteNode(const std::string& nodeId)
{
   json::Array params;
   params.push_back(nodeId);

   json::JsonRpcResponse response;
   Error error = runRpcSend("/delete-node", params, &response);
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
   Error error = runRpcSend("/reset-cluster", json::Array(), &response);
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
         Error error = lockUser(options.user());
         if (error)
         {
            LOG_ERROR(error);
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "unlock-user")
      {
         Error error = unlockUser(options.user());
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
      else if (options.command() == "reset-cluster")
      {
         Error error = resetCluster();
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
