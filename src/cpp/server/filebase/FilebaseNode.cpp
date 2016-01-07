/*
 * FilebaseNode.cpp
 *
 * Copyright (C) 2009-16 by RStudio, Inc.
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

#include <iostream>
#include <core/json/JsonRpc.hpp>

#include <sys/time.h>

#include "FilebaseNode.hpp"
#include "Filebase.hpp"

namespace rstudio {
namespace filebase {
namespace {

core::Error invalidKeyError(const std::string& key,
                            const core::ErrorLocation& location)
{
   core::Error err(core::json::errc::ExecutionError, location);
   err.addProperty("message", "Invalid key '" + key + "'");
   return err;
}

bool expiredListener(boost::shared_ptr<FilebaseEventListener> listener)
{
   return listener->isExpired();
}

} // anonymous namespace

// Base node ------------------------------------------------------------------

FilebaseNode::FilebaseNode(const std::string& key,
                           boost::shared_ptr<FilebaseNode> parent,
                           Filebase* base):
   parent_(parent),
   base_(base),
   key_(key)
{
}

FilebaseNode::~FilebaseNode()
{
}

void FilebaseNode::fireEvent(EventType type, const std::string& key,
                             core::json::Value data)
{
   base_->fireEvent(path(), type, key, data);
}

std::string FilebaseNode::key()
{
   return key_;
}

std::string FilebaseNode::path()
{
   if (parent_) 
      return parent_->path() + "/" + key_;
   return "";
}


boost::shared_ptr<FilebaseNode> FilebaseNode::parent()
{
   return parent_;
}

// Container node -------------------------------------------------------------

FilebaseContainerNode::FilebaseContainerNode(
      const std::string& key,
      boost::shared_ptr<FilebaseNode> parent,
      Filebase* base):
   FilebaseNode(key, parent, base)
{
}

std::vector<std::string> FilebaseContainerNode::getChildKeys()
{
   std::vector<std::string> keys;
   for(std::map<std::string, boost::shared_ptr<FilebaseNode> >::iterator it =
         children_.begin();
       it != children_.end();
       it++)
   {
      keys.push_back(it->first);
   }
   return keys;
}

void FilebaseContainerNode::addChild(const std::string &name,
                                     boost::shared_ptr<FilebaseNode> node)
{
   children_[name] = node;

   // if there's non-null content, fire a child_added event
   const core::json::Value& data = node->dataSnapshot();
   if (data.type() != core::json::NullType)
      fireEvent(ChildAdded, name, data);
}

core::Error FilebaseContainerNode::removeChild(const std::string& name)
{
   std::map<std::string, boost::shared_ptr<FilebaseNode> >::iterator it =
         children_.find(name);
   if (it != children_.end())
   {
      boost::shared_ptr<FilebaseNode> node = it->second;

      // remove the child
      fireEvent(ChildRemoved, name, node->dataSnapshot());

      // emit the new null value as the value of this subtree
      fireEvent(ChildChanged, name, core::json::Value());

      children_.erase(it);

      // update parent if applicable
      if (parent())
         parent()->fireEvent(ChildChanged, key(), dataSnapshot());

      return core::Success();
   }

   return invalidKeyError(name, ERROR_LOCATION);
}

core::Error FilebaseContainerNode::replaceChild(
      const std::string &name,
      boost::shared_ptr<FilebaseNode> node)
{
   std::map<std::string, boost::shared_ptr<FilebaseNode> >::iterator it =
         children_.find(name);
   if (it != children_.end())
   {
      boost::shared_ptr<FilebaseValueNode> valueNode =
            boost::dynamic_pointer_cast<FilebaseValueNode>(it->second);
      if (valueNode && valueNode->dataSnapshot() == core::json::Value())
      {
         // we're replacing a null value node with an actual value; treat as
         // a child add
         fireEvent(ChildAdded, name, node->dataSnapshot());
      }
      else
      {
         fireEvent(ChildChanged, name, node->dataSnapshot());
      }

      // value nodes fire their events on construction, container nodes on
      // attach
      if (!valueNode)
      {
         node->fireEvent(Value, name, node->dataSnapshot());
      }

      // replace the node
      children_[name] = node;

      // fire parent's child_changed as well. CONSIDER: should this recurse all
      // the way up the chain?
      if (parent())
      {
         parent()->fireEvent(ChildChanged, key(), dataSnapshot());
      }

      return core::Success();
   }
   return invalidKeyError(name, ERROR_LOCATION);
}

boost::shared_ptr<FilebaseNode> FilebaseContainerNode::getChild(
      const std::string &name)
{
   std::map<std::string, boost::shared_ptr<FilebaseNode> >::iterator it =
         children_.find(name);
   if (it != children_.end())
   {
      return it->second;
   }
   return boost::shared_ptr<FilebaseNode>();
}

core::json::Value FilebaseContainerNode::dataSnapshot(
      const std::string& startKey)
{
   core::json::Object container;
   bool started = startKey.empty();
   for (std::map<std::string, boost::shared_ptr<FilebaseNode> >::iterator it =
         children_.begin();
        it != children_.end();
        it++)
   {
      // if we're only looking for values past a start key, don't start 
      // returning values until we get there
      if (!started)
      {
         if (startKey == it->first)
            started = true;
         else
            continue;
      }
      container[it->first] = it->second->dataSnapshot();
   }
   return container;
}

// Value node -----------------------------------------------------------------

FilebaseValueNode::FilebaseValueNode(const std::string& key,
                                     boost::shared_ptr<FilebaseNode> parent,
                                     Filebase* base,
                                     core::json::Value val):
   FilebaseNode(key, parent, base)
{
   setValue(val);
}

void FilebaseValueNode::setValue(core::json::Value val)
{
   if (val.type() == core::json::StringType &&
       val.get_str() == TIMESTAMP_KEY)
   {
      struct timeval time;
      gettimeofday(&time, NULL);
      boost::uint64_t ms = static_cast<boost::uint64_t>(
               time.tv_sec * 1000L + time.tv_usec / 1000);
      value_ = ms;
   }
   else
   {
      value_ = val;
   }
   fireEvent(Value, key(), value_);
}

core::json::Value FilebaseValueNode::dataSnapshot(const std::string&)
{
   return value_;
}

} // namespace filebase
} // namespace rstudio
