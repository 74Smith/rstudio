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
#include <core/json/Json.hpp>

#include "FilebaseEvents.hpp"
#include "FilebaseEventListener.hpp"

namespace rstudio {

class FilebaseNode
{
public:
   FilebaseNode(boost::shared_ptr<FilebaseNode> parent);
   boost::shared_ptr<FilebaseNode> parent();
   virtual core::json::Value dataSnapshot() = 0;
   virtual ~FilebaseNode();
   void addEventListener(EventType type,
                         boost::shared_ptr<FilebaseEventListener> listener);
protected:
   std::vector<std::vector<boost::shared_ptr<FilebaseEventListener> > >
      listeners_;
private:
   boost::shared_ptr<FilebaseNode> parent_;
};

class FilebaseContainerNode: public FilebaseNode
{
public:
   FilebaseContainerNode(boost::shared_ptr<FilebaseNode> parent);
   void addChild(const std::string& name, boost::shared_ptr<FilebaseNode> node);
   void removeChild(const std::string& name);
   boost::shared_ptr<FilebaseNode> getChild(const std::string& name);
   core::json::Value dataSnapshot();
private:
   std::map<std::string, boost::shared_ptr<FilebaseNode> > children_;
};

class FilebaseValueNode: public FilebaseNode
{
public: 
   FilebaseValueNode(boost::shared_ptr<FilebaseNode> parent,
                     const std::string& val);
   std::string value();
   void setValue(const std::string& val);
   core::json::Value dataSnapshot();
private:
   std::string value_;
};

}
