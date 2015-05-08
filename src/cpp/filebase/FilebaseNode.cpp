/*
 * FilebaseNode.cpp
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

#include <iostream>

#include "FilebaseNode.hpp"

namespace rstudio {

// Base node ------------------------------------------------------------------

FilebaseNode::FilebaseNode(boost::shared_ptr<FilebaseNode> parent):
   listeners_(EventTypeMax),
   parent_(parent)
{
}

boost::shared_ptr<FilebaseNode> FilebaseNode::parent()
{
   return parent_;
}

FilebaseNode::~FilebaseNode()
{
}

void FilebaseNode::addEventListener(EventType type,
                                    boost::shared_ptr<FilebaseEventListener>
                                       listener)
{
   listeners_[type].push_back(listener);
}

// Container node -------------------------------------------------------------

FilebaseContainerNode::FilebaseContainerNode(
      boost::shared_ptr<FilebaseNode> parent):
   FilebaseNode(parent)
{
}

void FilebaseContainerNode::addChild(const std::string &name,
                                     boost::shared_ptr<FilebaseNode> node)
{
   children_[name] = node;

   // fire the ChildAdded event to anyone listening
   for (unsigned i = 0; i < listeners_[ChildAdded].size(); i++)
   {
      listeners_[ChildAdded][i]->fire(node->dataSnapshot());
   }
}

void FilebaseContainerNode::removeChild(const std::string& name)
{
   std::map<std::string, boost::shared_ptr<FilebaseNode> >::iterator it =
         children_.find(name);
   if (it != children_.end())
   {
      boost::shared_ptr<FilebaseNode> node = it->second;
      for (unsigned i = 0; i < listeners_[ChildRemoved].size(); i++)
      {
         listeners_[ChildRemoved][i]->fire(node->dataSnapshot());
      }
      children_.erase(it);
   }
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

core::json::Value FilebaseContainerNode::dataSnapshot()
{
   core::json::Object container;
   for (std::map<std::string, boost::shared_ptr<FilebaseNode> >::iterator it =
         children_.begin();
        it != children_.end();
        it++)
   {
      container[it->first] = it->second->dataSnapshot();
   }
   return container;
}

// Value node -----------------------------------------------------------------

FilebaseValueNode::FilebaseValueNode(boost::shared_ptr<FilebaseNode> parent,
                                     const std::string& val):
   FilebaseNode(parent),
   value_(val)
{
}

std::string FilebaseValueNode::value()
{
   return value_;
}

void FilebaseValueNode::setValue(const std::string& val)
{
   value_ = val;
}

core::json::Value FilebaseValueNode::dataSnapshot()
{
   return core::json::Value(value_);
}

}
