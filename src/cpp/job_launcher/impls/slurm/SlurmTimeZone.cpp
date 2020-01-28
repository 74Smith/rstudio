/*
* SlurmTimezone.cpp
*
* Copyright (C) 2019 by RStudio, Inc.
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

#include "SlurmTimeZone.hpp"

#include <cmath>

#include <boost/algorithm/string.hpp>

#include <core/system/PosixProcess.hpp>

#include <launcher/Util.hpp>

#include "CommandUtils.hpp"
#include "Options.hpp"
#include "SlurmCommand.hpp"
#include "SlurmError.hpp"

using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

SlurmTimeZone::SlurmTimeZone(boost::asio::io_service& ioService) :
   slurmServiceUser_(options().slurmServiceUser()),
   refreshTimer_(ioService, boost::posix_time::hours(1))
{
}

Error SlurmTimeZone::initialize()
{
   Error error = setTz();
   if (error)
      return error;

   boost::weak_ptr<SlurmTimeZone> instance(shared_from_this());
   refreshHandler_ = [instance](boost::system::error_code ec)
   {
      if (ec)
         LOG_ERROR(Error(ec, ERROR_LOCATION));
      if (ec != boost::asio::error::operation_aborted)
      {
         if (boost::shared_ptr<SlurmTimeZone> impl = instance.lock())
         {
            Error error = impl->setTz();
            if (error)
               LOG_ERROR(error);

            boost::unique_lock<boost::mutex> lock(impl->mutex_);
            impl->refreshTimer_.expires_from_now(boost::posix_time::hours(1));
            impl->refreshTimer_.async_wait(impl->refreshHandler_);
         }
      }
   };

   refreshTimer_.async_wait(refreshHandler_);

   return Success();
}

boost::posix_time::ptime SlurmTimeZone::parseTime(const std::string& timeStr)
{
   static const boost::regex timeRegex("\\d{4}-\\d{2}-\\d{2}T\\d{2}:\\d{2}:\\d{2}(?:.\\d+)?");
   if (!boost::regex_match(timeStr, timeRegex))
      return boost::posix_time::not_a_date_time;

   boost::posix_time::ptime time =
      boost::date_time::parse_delimited_time<boost::posix_time::ptime>(timeStr, 'T');

   // Lock so the timezone difference doesn't change while we're using it.
   boost::unique_lock<boost::mutex> lock(mutex_);
   return time - tzDiff_;
}

Error SlurmTimeZone::setTz()
{
   boost::local_time::time_zone_ptr tz;
   Error error = getTzFromDate(&tz);
   if (error)
   {
      boost::posix_time::time_duration tDiff;
      error = getTzFromDiff(&tDiff);
      if (error)
         return error;
      else
      {
         boost::unique_lock<boost::mutex> lock(mutex_);
         tzDiff_ = tDiff;
      }
   }
   else
   {
      boost::unique_lock<boost::mutex> lock(mutex_);
      tzDiff_ = tz->base_utc_offset();
   }

   return Success();
}

Error SlurmTimeZone::getTzFromDate(boost::local_time::time_zone_ptr* pTz)
{
   // We need to initialize the timezone. Best way would be the "date" command line utility.
   ProcessResult result;
   Error error = command_utils::runCommand(
      "date",
      options().slurmServiceUser(),
      { "+%:z" },
      &result);

   if (error)
      return error;
   if (result.exitStatus != 0)
      return systemError(
         result.exitStatus,
         "`date` command failed" + (result.stdErr.empty()? "" : ": " + result.stdErr),
         ERROR_LOCATION);

   if (!result.stdErr.empty())
      util::debugLog(
         [result]()
         {
            return "Received standard error output while retrieving the timezone: " + result.stdErr;
         });

   try
   {
      std::string tzStr = boost::trim_copy_if(result.stdOut, boost::is_any_of(" \r\n\t"));
      boost::local_time::time_zone_ptr tz(new boost::local_time::posix_time_zone(tzStr));
      *pTz = tz;
   }
   catch (const std::exception& e)
   {
      LOG_ERROR_MESSAGE("Failed to convert `date +%z` output to timzone: " +
                        result.stdOut +
                        ". Error: " + e.what());
      return Error(errc::ParseError, ERROR_LOCATION);
   }

   return Success();
}

Error SlurmTimeZone::getTzFromDiff(boost::posix_time::time_duration* pTdiff)
{
   // Second best way is to get the current time on the system from the first line of
   // `scontrol show config` and calculate the difference. This is a little less accurate and
   // will require some rounding probably.
   SlurmCommand configCmd = SlurmCommands::Control();
   configCmd.args().push_back(ControlOptions::Show().toString());
   configCmd.args().push_back(ControlOptions::Config().toString());

   ProcessResult result;
   Error error = command_utils::runCommand(
      configCmd.command(),
      options().slurmServiceUser(),
      configCmd.args(),
      &result);

   // Try to get the current time as close to the slurm command time as possible.
   boost::posix_time::ptime utcTime = boost::posix_time::microsec_clock::universal_time();

   if (error)
      return error;

   if (!result.exitStatus)
      return systemError(
         result.exitStatus,
         "Could not retrieve Slurm cluster timezone.",
         ERROR_LOCATION);

   if (!result.stdErr.empty())
      util::debugLog(
         [result]()
         {
            return "Received standard error output while retrieving time: " + result.stdErr;
         });

   if (result.stdOut.empty())
   {
      LOG_ERROR_MESSAGE("Failed to retrieve `scontrol show config` response.");
      return Error(errc::InvalidResponse, ERROR_LOCATION);
   }

   std::string timeStr;
   {
      std::vector<std::string> lines, words;
      boost::split(lines, result.stdOut, boost::is_any_of("\n\r"));
      boost::split(words, lines[0], boost::is_any_of(" \t"));
      timeStr = words[words.size() - 1];
   }

   boost::posix_time::ptime serverTime =
      boost::date_time::parse_delimited_time<boost::posix_time::ptime>(timeStr, 'T');

   boost::posix_time::time_duration diff = serverTime - utcTime;
   int minutes = std::lroundf(diff.minutes() / 30.0) * 30;
   int hours = diff.hours();
   if (minutes == 60)
   {
      ++hours;
      minutes = 0;
   }

   *pTdiff = boost::posix_time::time_duration(hours, minutes, 0, 0);
   return Success();
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
