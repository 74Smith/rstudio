/*
 * AuditUtils.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */


#include <monitor/audit/AuditUtils.hpp>

#include <core/Error.hpp>

#include <core/json/JsonRpc.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace monitor {
namespace audit {

json::Object commandToJson(const Command& command)
{
   json::Object commandJson;
   commandJson["username"] = command.username;
   commandJson["timestamp"] = command.timestamp;
   commandJson["command"] = command.command;
   return commandJson;
}

Error commandFromJson(const json::Object& commandJson, Command* pCommand)
{
   std::string username, command;
   double timestamp;
   Error error = json::readObject(commandJson,
                                  "username", &username,
                                  "timestamp", &timestamp,
                                  "command", &command);
   if (error)
      return error;

   *pCommand = Command(username, timestamp, command);

   return Success();
}


} // namespace audit
} // namespace monitor
} // namespace rstudio



