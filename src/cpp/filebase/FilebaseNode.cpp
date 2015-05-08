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

// Base node ------------------------------------------------------------------

FilebaseNode::FilebaseNode(boost::shared_ptr<FilebaseNode> parent):
   parent_(parent)
{
}

const FilebaseNode& FilebaseNode::parent()
{
   return *parent_;
}

FilebaseNode::~FilebaseNode()
{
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
