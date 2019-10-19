/*
 * FilebaseNode.hpp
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
#include <map>
#include <boost/shared_ptr.hpp>
#include <boost/function.hpp>
#include <shared_core/json/Json.hpp>

#include "FilebaseEvents.hpp"
#include "FilebaseEventListener.hpp"

// a special value sent by the client to indicate that an object's value
// should be stamped with the current time by the server
#define TIMESTAMP_KEY "_filebase_timestamp"

namespace rstudio {
namespace filebase {

// forward declare filebase
class Filebase;

class FilebaseNode
{
public:
   FilebaseNode(const std::string& key, boost::shared_ptr<FilebaseNode> parent,
         Filebase* base);
   virtual ~FilebaseNode();

   boost::shared_ptr<FilebaseNode> parent();
   core::Error removeEventListener(EventType type,
                                   const std::string& key);
   void fireEvent(EventType type, const std::string& key,
                  core::json::Value data);


   virtual core::json::Value dataSnapshot(const std::string& startKey = "") = 0;
   std::string key();
   std::string path();
private:
   boost::shared_ptr<FilebaseNode> parent_;
   Filebase* base_;
   std::string key_;
};

class FilebaseContainerNode: public FilebaseNode
{
public:
   FilebaseContainerNode(const std::string& key,
                         boost::shared_ptr<FilebaseNode> parent,
                         Filebase* base);
   void addEventListener(
         const std::string& startKey,
         EventType type,
         boost::shared_ptr<FilebaseEventListener> listener);
   void addChild(const std::string& name, boost::shared_ptr<FilebaseNode> node);
   core::Error replaceChild(const std::string& name,
                            boost::shared_ptr<FilebaseNode> node);
   core::Error removeChild(const std::string& name);
   boost::shared_ptr<FilebaseNode> getChild(const std::string& name);
   core::json::Value dataSnapshot(const std::string& startKey = "");
   std::vector<std::string> getChildKeys();
private:
   std::map<std::string, boost::shared_ptr<FilebaseNode> > children_;
};

class FilebaseValueNode: public FilebaseNode
{
public: 
   FilebaseValueNode(const std::string& key,
                     boost::shared_ptr<FilebaseNode> parent,
                     Filebase* base,
                     core::json::Value val);
   void setValue(core::json::Value val);
   core::json::Value dataSnapshot(const std::string& startKey = "");
private:
   core::json::Value value_;
};

}
}
