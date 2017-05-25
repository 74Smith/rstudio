#ifndef ADMIN_NOTIFICATION_HPP
#define ADMIN_NOTIFICATION_HPP

#include <string>
#include <vector>

#include <boost/date_time/posix_time/posix_time.hpp>

#include <core/Error.hpp>
#include <core/FileLock.hpp>
#include <core/FilePath.hpp>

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

class AdminNotificationHandler
{
public:
   AdminNotificationHandler();
   virtual ~AdminNotificationHandler();

   void start();
   void stop();

private:
   void parseNotificationEntries(const std::string& contents,
                                 std::vector<NotificationEntry> *pOutEntries);
   core::Error parseNotificationEntry(const std::string& notificationStr,
                                      NotificationEntry *outEntry);
   void handleNewAdminNotifications();

   // file monitor callbacks
   void handleAdminNotificationFileChanged(const std::vector<core::system::FileChangeEvent>& changes);
   bool adminNotificationFileFilter(const core::FileInfo& file);
   void onRegistered(core::system::file_monitor::Handle handle);

   // member variables
   core::FilePath notificationsFile_;
   core::FilePath deliveredNotificationsFile_;
   boost::shared_ptr<core::FileLock> fileLock_;
   std::vector<unsigned char> key_;
   core::system::file_monitor::Handle fileMonitorHandle_;
};

void initializeAdminNotificationHandler();
AdminNotificationHandler& adminNotificationHandler();

}
}


#endif // ADMINNOTIFICATIONHANDLER_H
