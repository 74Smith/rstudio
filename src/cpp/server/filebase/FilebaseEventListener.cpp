/*
 * FilebaseEventListener.cpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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

#include <string>

#include "FilebaseEvents.hpp"
#include "FilebaseEventListener.hpp"

namespace rstudio {
namespace filebase {

FilebaseEventListener::FilebaseEventListener(
      boost::function<void(const std::string&, core::json::Value)> callback,
      const std::string& key, 
      const std::string& startKey, 
      EventType type, 
      bool once):
   callback_(callback),
   key_(key),
   startKey_(startKey),
   type_(type),
   once_(once),
   fired_(false)
{
}

void FilebaseEventListener::fire(const std::string& key,
                                 core::json::Value data)
{
   if (!isExpired())
   {
      callback_(key, data);
      fired_ = true;
   }
}

bool FilebaseEventListener::isExpired() const
{
   return once_ && fired_;
}

std::string FilebaseEventListener::key() const
{
   return key_;
}

std::string FilebaseEventListener::startKey() const
{
   return startKey_;
}

EventType FilebaseEventListener::type() const
{
   return type_;
}

} // namespace filebase
} // namespace rstudio
