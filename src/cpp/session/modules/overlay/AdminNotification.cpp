/*
 * AdminNotification.cpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#include "AdminNotification.hpp"

#include <algorithm>

#include <boost/foreach.hpp>
#include <boost/algorithm/hex.hpp>
#include <boost/algorithm/string.hpp>

#include <core/DateTime.hpp>
#include <core/Exec.hpp>
#include <core/FileSerializer.hpp>
#include <core/json/Json.hpp>
#include <core/text/DcfParser.hpp>
#include <core/system/Crypto.hpp>
#include <core/system/FileChangeEvent.hpp>

#include <session/SessionClientEvent.hpp>
#include "../../SessionClientEventQueue.hpp"
#include <session/SessionConstants.hpp>
#include <session/SessionOptions.hpp>
#include <session/SessionModuleContext.hpp>

using namespace rstudio;
using namespace rstudio::core;

namespace rstudio {
namespace session {

AdminNotificationHandler& adminNotificationHandler()
{
   static AdminNotificationHandler instance;
   return instance;
}

AdminNotificationHandler::AdminNotificationHandler() :
                          notificationsFile_(std::string(kServerSettingsDir) + "/notifications.conf"),
                          deliveredNotificationsFile_(options().userScratchPath().absolutePath() + "/delivered_notifications"),
                          fileLock_(FileLock::createDefault())
{
   key_.push_back('N');
   key_.push_back('O');
   key_.push_back('T');
   key_.push_back('I');
   key_.push_back('F');
   key_.push_back('I');
   key_.push_back('C');
   key_.push_back('A');
   key_.push_back('T');
   key_.push_back('I');
   key_.push_back('O');
   key_.push_back('N');
   key_.push_back('S');
}

AdminNotificationHandler::~AdminNotificationHandler()
{
}

void AdminNotificationHandler::parseNotificationEntries(const std::string& contents,
                                                        std::vector<NotificationEntry> *pOutEntries)
{
   // split the file contents by two newlines
   // each entry will be treated as its own dcf file
   // this will allow every notification to use dcf format
   // which is easy to understand and use
   size_t pos = 0;
   while (pos < contents.size() - 1)
   {
      size_t lastFoundPos = contents.find("\n\n", pos);
      if (lastFoundPos == std::string::npos)
         lastFoundPos = contents.size() - 1;

      std::string notificationStr = contents.substr(pos, lastFoundPos - pos);

      // check if the notification lines are all comments or whitespace
      // if so, then we will skip this entry
      bool skipEntry = true;
      std::vector<std::string> notificationLines;
      boost::algorithm::split(notificationLines, notificationStr, boost::is_any_of("\n"));
      BOOST_FOREACH(const std::string& line, notificationLines)
      {
         // check for comment
         if (line.empty() || (line.size() > 0 && line.at(0) == '#'))
            continue;


         // check if line is any non-whitespace characters
         for (size_t i = 0; i < line.size(); ++i)
         {
            if (!std::isspace(line.at(i)))
            {
               // as soon as we know not to skip the entry
               // stop looping
               skipEntry = false;
               break;
            }
         }

         if (!skipEntry)
            break;
      }

      if (!skipEntry)
      {
         NotificationEntry notification;
         Error error = parseNotificationEntry(notificationStr, &notification);

         if (error)
         {
            LOG_ERROR(error);
         }
         else
         {
            pOutEntries->push_back(notification);
         }
      }

      pos = lastFoundPos + 2;
   }
}

void AdminNotificationHandler::appendTimeZoneStr(std::string *pDate)
{
   pDate->append(date_time::getUtcOffsetString());
}

// used to coerce dates into the appropriate long format
// this can transform the following formats into the desired
// "%Y-%m-%d %H:%M:%S %ZP" format:
// YYYY-mm-dd
// YYYY-mm-dd HH:MM
void AdminNotificationHandler::formatDate(std::string *pDate,
                                          const std::string& defaultHours,
                                          const std::string& defaultMinutes,
                                          const std::string& defaultSeconds)
{
   boost::trim(*pDate);

   if (pDate->size() == 10)
   {
      // the specified time is in YYYY-MM-DD format, so we need
      // set the entire time portion
      pDate->append(" ").append(defaultHours).append(":").append(defaultMinutes)
                        .append(":").append(defaultSeconds).append(" ");

      // append the local time zone
      appendTimeZoneStr(pDate);
   }
   else if (pDate->size() == 16)
   {
      // the specified time is in YYYY-MM-DD HH:mm format
      // so add the specified default seconds
      pDate->append(":").append(defaultSeconds).append(" ");

      // append the local time zone
      appendTimeZoneStr(pDate);
   }
}

Error AdminNotificationHandler::parseNotificationEntry(const std::string& notificationStr,
                                                       NotificationEntry *outEntry)
{
   std::map<std::string, std::string> fields;
   std::string err;

   Error error = text::parseDcfFile(notificationStr, true, &fields, &err);
   if (error)
   {
      LOG_WARNING_MESSAGE(std::string("Could not parse notifications.conf: ") + err);
      return error;
   }

   std::string& startTimeStr = fields["StartTime"];
   std::string& endTimeStr = fields["EndTime"];
   const std::string& message = fields["Message"];

   if (message.empty() || endTimeStr.empty())
   {
      LOG_WARNING_MESSAGE("Could not parse notification found in notifications.conf: Message and EndTime fields are required");
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
   }

   // convert the time strings to ptimes
   if (startTimeStr.empty())
   {
      outEntry->startTime = boost::posix_time::second_clock::universal_time();
   }
   else
   {
      formatDate(&startTimeStr, "00", "00", "00");
      if (!date_time::parseUtcTimeFromIsoString(startTimeStr,
                                                &outEntry->startTime))

      {
         LOG_WARNING_MESSAGE("Could not parse notification found in notifications.conf: Invalid StartTime specified: " + startTimeStr);
         return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
      }
   }

   formatDate(&endTimeStr, "23", "59", "59");
   if (!date_time::parseUtcTimeFromIsoString(endTimeStr,
                                             &outEntry->endTime))
   {
      LOG_WARNING_MESSAGE("Could not parse notification found in notifications.conf: Invalid EndTime specified: " + endTimeStr);
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
   }

   outEntry->message = message;

   // rewrite the entry string to include just the expected parameters
   // this also conveniently handles removing comment line for us
   // so comments can be added freely without affecting the hash value
   // of the notification
   outEntry->entryStr = std::string("StartTime: ") + startTimeStr + "\nEndTime: " + endTimeStr + "\nMessage: " + message;

   return Success();
}

Error AdminNotificationHandler::readDeliveredNotificationHashes(std::vector<std::string> *pHashes)
{
   if (!deliveredNotificationsFile_.exists())
   {
      Error error = deliveredNotificationsFile_.ensureFile();

      if (error)
      {
         return error;
      }
   }

   std::string deliveredNotifications;
   Error error = readStringFromFile(deliveredNotificationsFile_,
                                    &deliveredNotifications,
                                    string_utils::LineEndingPosix);

   if (!error)
   {
      // read the notification hashes (one per line)
      boost::algorithm::split(*pHashes, deliveredNotifications, boost::is_any_of("\n"));
      return Success();
   }
   else
   {
      LOG_ERROR(error);
      return error;
   }
}

void AdminNotificationHandler::handleNewAdminNotifications()
{
   // read the notifications from the notifications.conf file
   if (!notificationsFile_.exists())
      return;

   std::string contents;
   Error error = readStringFromFile(notificationsFile_,
                                    &contents,
                                    string_utils::LineEndingPosix);

   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   std::vector<NotificationEntry> notifications;
   parseNotificationEntries(contents, &notifications);

   // read the delivered notifications
   std::vector<std::string> notificationHashes;
   error = readDeliveredNotificationHashes(&notificationHashes);
   if (error)
      LOG_ERROR(error);

   BOOST_FOREACH(const NotificationEntry& notification, notifications)
   {
      // get the current UTC time
      boost::posix_time::ptime currentTime = boost::posix_time::second_clock::universal_time();

      // check to see the current time falls within the notification window
      // if it doesn't, do not deliver it or update the delivered notifications file
      if (!(notification.startTime <= currentTime && currentTime <= notification.endTime))
      {
         if (notification.startTime > currentTime && notification.endTime > notification.startTime)
         {
            // if the start time is coming in the future, we need to create a timer for it
            // so we know to redeliver the notification when it is time
            // we will only create one timer per unique start time
            if (deliveryTimes_.find(notification.startTime) == deliveryTimes_.end())
            {
               deliveryTimes_.insert(notification.startTime);

               boost::posix_time::time_duration duration = notification.startTime - currentTime;
               module_context::scheduleDelayedWork(duration,
                                                   boost::bind(&AdminNotificationHandler::handleNewAdminNotifications,
                                                               this));
            }
         }

         continue;
      }

      std::string hash;

      // calculate the hash of the notification we just received
      // we use HMAC_SHA2 because of its extremely low collision rate
      // we use a hardcoded and simple key for the hash calulation
      // because the hashes do not need to be crpytographically secure
      std::vector<unsigned char> hashVector;
      error = system::crypto::HMAC_SHA2(notification.entryStr, key_, &hashVector);
      if (!error)
      {
         // conver the byte array into a hex string
         boost::algorithm::hex(hashVector.begin(), hashVector.end(), std::back_inserter(hash));
      }
      else
      {
         // if we cannot create the notification hash
         // we will not deliver the notification
         // this should be extremely rare
         LOG_ERROR(error);
         continue;
      }

      // check to see if we have already sent this notification
      // we do this by hashing the notification string and checking
      // user preferences for the existence of the hash
      // see if the hash is contained within the file via binary search
      if (std::binary_search(notificationHashes.begin(), notificationHashes.end(), hash))
      {
         // hash found, so do not redeliver this notification
         continue;
      }

      // deliver the notification
      json::Object data;
      data["id"] = hash;
      data["message"] = notification.message;
      session::ClientEvent notificationEvent(session::client_events::kAdminNotification, data);
      session::module_context::enqueClientEvent(notificationEvent);
   }
}

void AdminNotificationHandler::handleAdminNotificationFileChanged(const std::vector<system::FileChangeEvent>& events)
{
   if (events.empty())
      return;

   bool fileModified = false;
   BOOST_FOREACH(const system::FileChangeEvent& event, events)
   {
      // we consider the notifications.conf file modified if it was modified or added
      // some applications completely rewrite a new file instead of modifying it in place
      if (event.type() == system::FileChangeEvent::FileModified || event.type() == system::FileChangeEvent::FileAdded)
      {
         fileModified = true;
         break;
      }
   }

   if (fileModified)
      handleNewAdminNotifications();
}

Error AdminNotificationHandler::persistNotificationHash(const std::string& hash)
{
   // if the hash is empty, that means the hash could not be created
   // thus, we will not attempt to store it in the delivered notifications file
   if (hash.empty())
      return Success();

   // add the notification to the list of delivered notifications
   ScopedFileLock fileLock(fileLock_, FilePath(options().userScratchPath().absolutePath() + "/delivered_notifications.lock"));
   Error error = fileLock.error();
   if (error)
   {
      // if we could not acquire the lock, some other session has.
      // simply do nothing, as the other session will write the latest data
      return Success();
   }

   // get the delivered hashes
   std::vector<std::string> notificationHashes;
   error = readDeliveredNotificationHashes(&notificationHashes);
   if (error)
      LOG_ERROR(error);

   // if this hash that was acknowledged has already been persisted, do nothing
   if (std::binary_search(notificationHashes.begin(), notificationHashes.end(), hash))
   {
      return Success();
   }

   // add the new hash to the list and sort it
   notificationHashes.push_back(hash);
   std::sort(notificationHashes.begin(), notificationHashes.end());

   // convert the vector of hashes into the string that will be written
   // to the delivered notifications file
   std::string notificationsStr = boost::algorithm::join(notificationHashes, "\n");

   // write the new hash list to the file
   error = writeStringToFile(deliveredNotificationsFile_, notificationsStr);
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   return Success();
}

Error AdminNotificationHandler::handleAcknowledgement(const json::JsonRpcRequest& request,
                                                      json::JsonRpcResponse* pResponse)
{
   // read hash param
   std::string hash;
   Error paramError = json::readParam(request.params, 0, &hash);
   if (paramError)
      return paramError;

   return persistNotificationHash(hash);
}

bool AdminNotificationHandler::adminNotificationFileFilter(const FileInfo& info)
{
   // we're only interested in notifications.conf
   FilePath filePath(info.absolutePath());
   std::string name = filePath.filename();
   return name == "notifications.conf";
}

void AdminNotificationHandler::onRegistered(system::file_monitor::Handle handle)
{
   fileMonitorHandle_ = handle;
}

void AdminNotificationHandler::start()
{
   // register for rpc acknowledgements
   session::module_context::registerRpcMethod(kAdminNotificationAcknowledged,
                                              boost::bind(&AdminNotificationHandler::handleAcknowledgement,
                                                          this,
                                                          _1,
                                                          _2));

   // handle the existing file before monitoring for new changes
   handleNewAdminNotifications();

   // set up a monitor to check for new changes
   system::file_monitor::Callbacks cb;
   cb.onRegistered = boost::bind(&AdminNotificationHandler::onRegistered, this, _1);
   cb.onFilesChanged = boost::bind(&AdminNotificationHandler::handleAdminNotificationFileChanged, this, _1);
   cb.onMonitoringError = boost::bind(log::logError, _1, ERROR_LOCATION);

   system::file_monitor::registerMonitor(FilePath(kServerSettingsDir),
                                         false,
                                         boost::bind(&AdminNotificationHandler::adminNotificationFileFilter, this, _1),
                                         cb);
}

void AdminNotificationHandler::stop()
{
   if (!fileMonitorHandle_.empty())
      system::file_monitor::unregisterMonitor(fileMonitorHandle_);
}

}
}
