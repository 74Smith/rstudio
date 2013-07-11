/*
 * Sessions.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include <admin/sessions/Sessions.hpp>

#include <boost/bind.hpp>
#include <boost/regex.hpp>
#include <boost/foreach.hpp>
#include <boost/algorithm/string/split.hpp>

#include <core/Error.hpp>
#include <core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>

#include <admin/AdminOptions.hpp>
#include <admin/AdminUtils.hpp>

using namespace core;

namespace admin {
namespace sessions {

namespace {

void onActiveSessionsCompleted(
      const core::system::ProcessResult& result,
      boost::function<void(const std::vector<SessionInfo>&)> onCompleted)
{
   // parse sessions
   std::vector<SessionInfo> sessions;
   if (result.exitStatus == EXIT_SUCCESS)
   {
      std::vector<std::string> lines;
      boost::algorithm::split(lines,
                              result.stdOut,
                              boost::algorithm::is_any_of("\r\n"));
      BOOST_FOREACH(const std::string& line, lines)
      {
         std::vector<std::string> fields;
         boost::algorithm::split(fields,
                                 line,
                                 boost::algorithm::is_any_of(":"));

         if (fields.size() == 7)
         {
            using namespace safe_convert;
            SessionInfo si;
            si.pid = stringTo<PidType>(fields[0], 0);
            si.startTime = date_time::timeFromSecondsSinceEpoch(
                                          stringTo<double>(fields[1], 0));
            si.username = fields[2];
            si.cpu = stringTo<double>(fields[3], 0);
            si.cpuPercent = stringTo<double>(fields[4], 0);
            si.memory = stringTo<double>(fields[5], 0);
            si.memoryPercent = stringTo<double>(fields[6], 0);
            sessions.push_back(si);
         }
         else if (!line.empty())
         {
            LOG_WARNING_MESSAGE("Non-matching session metrics line: " + line);
         }
      }
   }
   else
   {
      LOG_ERROR_MESSAGE("running active-sessions script: " + result.stdErr);
   }

   // invoke callback
   onCompleted(sessions);
}


} // anonymous namespace

Error getActiveSessions(
   boost::function<void(const std::vector<SessionInfo>&)> onCompleted)
{
   // path to active sessions script
   FilePath activeSessionsPath = admin::options().metricsPath().childPath(
                                                            "active-sessions");

   // run it
   return admin::utils::processSupervisor().runProgram(
            activeSessionsPath.absolutePath(),
            std::vector<std::string>(),
            std::string(),
            core::system::ProcessOptions(),
            boost::bind(onActiveSessionsCompleted, _1, onCompleted));
}


} // namesapce sessions
} // namespace admin



