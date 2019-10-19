/*
 * Filebase.hpp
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

#include <shared_core/json/Json.hpp>
#include <boost/function.hpp>
#include <shared_core/Error.hpp>

namespace rstudio {
namespace filebase {

// a map of paths to a list of registered event listeners at that path
typedef std::map<std::string, 
                 std::vector<boost::shared_ptr<FilebaseEventListener> > >
        ListenerRegs;

class Filebase
{
public: 
   Filebase();
   core::Error setValue(const std::string& path, core::json::Value val);
   core::Error remove(const std::string& path);
   core::json::Value get(const std::string& path);
   core::Error addEventListener(
         const std::string& path,
         bool newValues,
         boost::shared_ptr<FilebaseEventListener> listener);
   core::Error removeEventListener(
         const std::string& path,
         const std::string& key);
   void fireEvent(const std::string& path, EventType type, 
                  const std::string& key, core::json::Value data);

private:
   boost::shared_ptr<FilebaseNode> getRef(const std::string& path);
   void createValue(const std::string& path, core::json::Value val);
   boost::shared_ptr<FilebaseNode> nodeFromValue(
         const std::string& key,
         boost::shared_ptr<FilebaseNode> parent,
         core::json::Value val);

   boost::shared_ptr<FilebaseContainerNode> root_;
   ListenerRegs listeners_;
};

} // namespace filebase
} // namespace rstudio
