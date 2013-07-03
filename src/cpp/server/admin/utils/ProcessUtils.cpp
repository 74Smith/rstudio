/*
 * ProcessUtils.cpp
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

#include <admin/utils/ProcessUtils.hpp>

#include <boost/bind.hpp>
#include <boost/foreach.hpp>

#include <core/collection/Tree.hpp>
#include <core/system/FileScanner.hpp>

using namespace core;

namespace admin {
namespace utils {

namespace {

bool isNumeric(const std::string& s)
{
   std::string::const_iterator it = s.begin();
   while (it != s.end() && std::isdigit(*it)) ++it;
   return !s.empty() && it == s.end();
}

bool isProcProcessFolder(const FileInfo& f)
{
   return f.isDirectory() && isNumeric(FilePath(f.absolutePath()).filename());
}


} // namespace anonymous

Error getProcessInfo(pid_t pid, ProcessInfo* pInfo)
{
   return Success();
}

Error getProcessName(pid_t pid, std::string* pName)
{
   return Success();
}

Error getProcessList(std::vector<pid_t>* pList)
{
   tree<FileInfo> tree;
   system::FileScannerOptions options;
   options.recursive = false;
   options.filter = boost::bind(isProcProcessFolder, _1);
   system::scanFiles(FileInfo(FilePath("/proc")), options, &tree);


   return Success();
}

} // namespace utils
} // namesapce admin
