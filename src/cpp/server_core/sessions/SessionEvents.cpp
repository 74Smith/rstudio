/*
 * SessionEvents.cpp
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

#include <core/DateTime.hpp>

#include <server_core/sessions/SessionEvents.hpp>

namespace rstudio {
namespace server_core {
namespace sessions {

using namespace core;

Error SessionStatusEvent::fromJson(const json::Object &json, SessionStatusEvent* pOut)
{
   Error error = json::readObject(json, 
                                  "username", pOut->username,
                                  "sessionId", pOut->sessionId,
                                  "status", pOut->status,
                                  "pid", pOut->pid,
                                  "exitCode", pOut->exitCode);
   if (error)
      return error;

   return Success();
}

json::Object SessionStatusEvent::toJson() const
{
   json::Object object;
   object["username"] = username;
   object["status"] = status;
   object["sessionId"] = sessionId;
   object["pid"] = pid;
   object["exitCode"] = exitCode;

   return object;
}

Error InitSession::fromJson(const json::Object &json, InitSession* pOut)
{
   Error error = json::readObject(json,
                                  "username", pOut->username,
                                  "sessionId", pOut->sessionId,
                                  "editor", pOut->editor);
   if (error)
      return error;

   return Success();
}

json::Object InitSession::toJson() const
{
   json::Object object;
   object["username"] = username;
   object["sessionId"] = sessionId;
   object["editor"] = editor;

   return object;
}

Error SessionExit::fromJson(const json::Object &json, SessionExit* pOut)
{
   std::string startedStr, finishedStr;
   Error error = json::readObject(json, "username", pOut->username,
                                  "editor", pOut->editor, "state", pOut->state,
                                  "started", startedStr,
                                  "finished", finishedStr);
   if (error)
   {
      return error;
   }

   date_time::parseUtcTimeFromIso8601String(startedStr, &pOut->started);
   date_time::parseUtcTimeFromIso8601String(finishedStr, &pOut->finished);
   return Success();
}

json::Object SessionExit::toJson() const
{
   json::Object object;
   object["username"] = username;
   object["editor"] = editor;
   object["state"] = state;
   if (!started.is_not_a_date_time())
   {
      object["started"] = date_time::format(started, date_time::kIso8601Format);
   }
   if (!finished.is_not_a_date_time())
   {
      object["finished"] = date_time::format(finished, date_time::kIso8601Format);
   }
   return object;
}

Error SessionStatusUpdate::fromJson(const json::Object &json, SessionStatusUpdate* pOut)
{
   Error error = json::readObject(json,
                                  "username", pOut->username,
                                  "sessionId", pOut->sessionId,
                                  "status", pOut->status,
                                  "statusMessage", pOut->statusMessage);
   if (error)
      return error;

   return Success();
}

json::Object SessionStatusUpdate::toJson() const
{
   json::Object object;
   object["username"] = username;
   object["sessionId"] = sessionId;
   object["status"] = status;
   object["statusMessage"] = statusMessage;

   return object;
}

} // namespace sessions
} // namespace server_core
} // namespace rstudio
