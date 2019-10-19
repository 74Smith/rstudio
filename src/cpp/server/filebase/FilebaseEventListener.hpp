/*
 * FilebaseEventListener.hpp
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

#include <boost/function.hpp>

#include <shared_core/json/Json.hpp>

namespace rstudio {
namespace filebase{

class FilebaseEventListener
{
public:
   FilebaseEventListener(boost::function<void(const std::string&,
                                              core::json::Value)>,
                         const std::string& key, 
                         const std::string& startKey, 
                         EventType type, 
                         bool once);
   void fire(const std::string& key, core::json::Value data);
   std::string key() const;
   EventType type() const;
   std::string startKey() const;
   bool isExpired() const;

private:
   boost::function<void(const std::string&, core::json::Value)> callback_;
   std::string key_;
   std::string startKey_;
   EventType type_;
   bool once_;
   bool fired_;
};

} // namespace filebase
} // namespace rstudio
