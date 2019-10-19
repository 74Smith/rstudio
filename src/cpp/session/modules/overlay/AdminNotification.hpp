/*
 * AdminNotification.hpp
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

#ifndef ADMIN_NOTIFICATION_HPP
#define ADMIN_NOTIFICATION_HPP

#include <set>
#include <string>
#include <vector>

#include <boost/date_time/posix_time/posix_time.hpp>

#include <shared_core/Error.hpp>
#include <core/FileLock.hpp>
#include <shared_core/FilePath.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/system/FileMonitor.hpp>


namespace rstudio {
namespace session {

struct NotificationEntry
{
   boost::posix_time::ptime startTime;
   boost::posix_time::ptime endTime;
   std::string message;
   std::string entryStr;
};

class AdminNotificationHandler : boost::noncopyable
{
public:
   AdminNotificationHandler();
   virtual ~AdminNotificationHandler();

   void start();
   void stop();

   void handleNewAdminNotifications();

private:
   void parseNotificationEntries(const std::string& contents,
                                 std::vector<NotificationEntry> *pOutEntries);

   core::Error parseNotificationEntry(const std::map<std::string, std::string>& notificationEntry,
                                      NotificationEntry *outEntry);

   core::Error readDeliveredNotificationHashes(std::vector<std::string> *pHashes);

   core::Error handleAcknowledgement(const core::json::JsonRpcRequest& request,
                                     core::json::JsonRpcResponse* pResponse);

   core::Error persistNotificationHash(const std::string& hash);

   // date format utilities
   void appendTimeZoneStr(std::string *pDate);

   void formatDate(std::string *pDate,
                   const std::string& defaultHours,
                   const std::string& defaultMinutes,
                   const std::string& defaultSeconds);

   // file monitor callbacks
   void handleAdminNotificationFileChanged(const std::vector<core::system::FileChangeEvent>& changes);

   bool adminNotificationFileFilter(const core::FileInfo& file);

   void onRegistered(core::system::file_monitor::Handle handle);

   // member variables
   core::FilePath notificationsFile_;
   core::FilePath deliveredNotificationsFile_;

   // used to synchornize write access to the delivered notifications file
   boost::shared_ptr<core::FileLock> fileLock_;

   // used for computing SHA2 hashes
   std::vector<unsigned char> key_;

   // used to monitor the notifications file
   core::system::file_monitor::Handle fileMonitorHandle_;

   // used for tracnking notifications that aren't ready yet but will be in the future
   std::set<boost::posix_time::ptime> deliveryTimes_;
};

AdminNotificationHandler& adminNotificationHandler();

}
}


#endif // ADMINNOTIFICATIONHANDLER_H
