/*
 * SessionProcessUtils.hpp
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

#ifndef SERVER_ADMIN_UTILS_PROCESS_UTILS_HPP
#define SERVER_ADMIN_UTILS_PROCESS_UTILS_HPP

#include <core/Error.hpp>

#include <boost/date_time/posix_time/posix_time.hpp>

namespace admin {
namespace utils {

// See https://code.google.com/p/psutil/source/browse/psutil/_pslinux.py

struct ProcessInfo
{
   pid_t pid_;
   std::string name_;
   std::string username_;
   std::string cmdline_;
   std::string terminal_;
   boost::posix_time::ptime createTime_;
};

core::Error getProcessInfo(pid_t pid, ProcessInfo* pInfo);

core::Error getProcessName(pid_t pid, std::string* pName);

core::Error getProcessList(std::vector<pid_t> *pList);

} // namespace admin
} // namesapce session


#endif /* SERVER_ADMIN_UTILS_PROCESS_UTILS_HPP */
