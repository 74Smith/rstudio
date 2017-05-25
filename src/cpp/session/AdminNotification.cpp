#include "AdminNotification.hpp"

#include <algorithm>

#include <boost/foreach.hpp>
#include <boost/algorithm/hex.hpp>
#include <boost/algorithm/string.hpp>

#include <core/DateTime.hpp>
#include <core/FileSerializer.hpp>
#include <core/json/Json.hpp>
#include <core/text/DcfParser.hpp>
#include <core/system/Crypto.hpp>
#include <core/system/FileChangeEvent.hpp>

#include <session/SessionClientEvent.hpp>
#include "SessionClientEventQueue.hpp"
#include <session/SessionConstants.hpp>
#include <session/SessionOptions.hpp>

using namespace rstudio;
using namespace rstudio::core;

namespace rstudio {
namespace session {

namespace {
AdminNotificationHandler* s_pNotificationHandler = NULL;
}

void initializeAdminNotificationHandler()
{
   BOOST_ASSERT(s_pNotificationHandler == NULL);
   s_pNotificationHandler = new AdminNotificationHandler();
}

AdminNotificationHandler& adminNotificationHandler()
{
   return *s_pNotificationHandler;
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

      pos = lastFoundPos + 2;
   }
}

Error AdminNotificationHandler::parseNotificationEntry(const std::string& notificationStr,
                                                       NotificationEntry *outEntry)
{
   outEntry->entryStr = notificationStr;

   std::map<std::string, std::string> fields;
   std::string err;

   Error error = text::parseDcfFile(notificationStr, true, &fields, &err);
   if (error)
   {
      LOG_WARNING_MESSAGE(std::string("Could not parse notifications.conf: ") + err);
      return error;
   }

   const std::string& startTimeStr = fields["StartTime"];
   const std::string& endTimeStr = fields["EndTime"];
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
      if (!date_time::parseUtcTimeFromIsoString(startTimeStr,
                                                      &outEntry->startTime))

      {
         LOG_WARNING_MESSAGE("Could not parse notification found in notifications.conf: Invalid StartTime specified: " + startTimeStr);
         return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
      }
   }

   if (!date_time::parseUtcTimeFromIsoString(endTimeStr,
                                                   &outEntry->endTime))
   {
      LOG_WARNING_MESSAGE("Could not parse notification found in notifications.conf: Invalid EndTime specified: " + endTimeStr);
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
   }

   outEntry->message = message;

   return Success();
}

void AdminNotificationHandler::handleNewAdminNotifications()
{
   if (!notificationsFile_.exists())
      return;

   std::string contents;
   Error error = readStringFromFile(notificationsFile_, &contents);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   std::vector<NotificationEntry> notifications;
   parseNotificationEntries(contents, &notifications);

   BOOST_FOREACH(const NotificationEntry& notification, notifications)
   {
      // get the current UTC time
      boost::posix_time::ptime currentTime = boost::posix_time::second_clock::universal_time();

      // check to see the current time falls within the notification window
      // if it doesn't, do not deliver it or update the delivered notifications file
      if (!(notification.startTime <= currentTime && currentTime <= notification.endTime))
         continue;

      bool saveHashFile = true;
      std::vector<std::string> notificationHashes;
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
         // just deliver the notification
         saveHashFile = false;
         LOG_ERROR(error);
      }

      // check to see if we have already sent this notification
      // we do this by hashing the notification string and checking
      // user preferences for the existence of the hash
      if (!deliveredNotificationsFile_.exists())
      {
         Error error = deliveredNotificationsFile_.ensureFile();
         if (error)
         {
            // could not create delivered notifications file
            // we will still deliver the notification
            // the notifications will just be a bit more annoying to the user
            // since they will receive it every time the start a new session or
            // changes are made to the notifications.conf file
            saveHashFile = false;
            LOG_ERROR(error);
         }
      }
      else if (!hash.empty())
      {
         // only check if the hash is contained in the file if we actually created it
         std::string deliveredNotifications;
         Error error = readStringFromFile(deliveredNotificationsFile_, &deliveredNotifications);
         if (!error)
         {
            // read the notification hashes (one per line)
            boost::algorithm::split(notificationHashes, deliveredNotifications, boost::is_any_of("\n"));

            // see if the hash is contained within the file via binary search
            if (std::binary_search(notificationHashes.begin(), notificationHashes.end(), hash))
            {
               // hash found, so do not redeliver this notification
               continue;
            }
         }
         else
         {
            // as before, if we cannot read the delievered notifications file
            // we will go ahead and deliver the notification regardless
            saveHashFile = false;
            LOG_ERROR(error);
         }
      }

      // deliver the notification
      json::Object data;
      data["Message"] = notification.message;
      session::ClientEvent notificationEvent(session::client_events::kAdminNotification, data);
      session::clientEventQueue().add(notificationEvent);

      if (!saveHashFile)
         continue;

      // add the notification to the list of delivered notifications
      error = fileLock_->acquire(FilePath(options().userScratchPath().absolutePath() + "/delivered_notifications.lock"));
      if (error)
      {
         // if we could not acquire the lock, some other session has
         // simply do nothing, as the other session will write the latest data
         continue;
      }

      try
      {
         // add the new hash to the list and sort it
         notificationHashes.push_back(hash);
         std::sort(notificationHashes.begin(), notificationHashes.end());

         // convert the vector of hashes into the string that will be written
         // to the delivered notifications file
         std::string notificationsStr;
         BOOST_FOREACH(const std::string& notificationHash, notificationHashes)
         {
            notificationsStr += (notificationHash + '\n');
         }
         boost::trim(notificationsStr);

         // write the new hash list to the file
         Error error = writeStringToFile(deliveredNotificationsFile_, notificationsStr);
         if (error)
            LOG_ERROR(error);

         fileLock_->release();
      }
      catch (...)
      {
         // the lock is not released automatically on destruction
         // so we catch all here to make sure we explicitly release the lock
         LOG_WARNING_MESSAGE(std::string("Could not write updated notifications list to user scratch path: ") + options().userScratchPath().absolutePath());
         fileLock_->release();
      }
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

   if (!fileModified)
      return;

   handleNewAdminNotifications();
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
