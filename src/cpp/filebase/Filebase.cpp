/*
 * Filebase.cpp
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
#include <string>

#include <core/json/JsonRpc.hpp>

#include <boost/make_shared.hpp>
#include <boost/algorithm/string.hpp>

#include "FilebaseNode.hpp"
#include "Filebase.hpp"

namespace rstudio {
namespace {

core::Error invalidPathError(const std::string& path,
                             const core::ErrorLocation& location)
{
   core::Error err(core::json::errc::ParamInvalid, location);
   err.addProperty("message", "Invalid path '" + path + "'");
   return err;
}

std::string leafName(const std::string& path)
{
   size_t idx = path.find_last_of('/');
   if (idx == std::string::npos)
   {
      return path;
   }
   return path.substr(idx + 1);
}

} // anonymous namespace

Filebase::Filebase() :
   root_(boost::make_shared<FilebaseContainerNode>(
            boost::shared_ptr<FilebaseContainerNode>()))
{

}

void Filebase::setValue(const std::string& path, core::json::Value val)
{
   boost::shared_ptr<FilebaseNode> node = getRef(path);

   if (!node)
   {
      createValue(path, val);
   }
   else
   {
      boost::shared_ptr<FilebaseValueNode> valueNode =
            boost::dynamic_pointer_cast<FilebaseValueNode>(node);
      // TODO: it should be an error to set a value on a container node
      if (valueNode)
      {
         valueNode->setValue(val);
      }
   }
}

core::Error Filebase::remove(const std::string &path)
{
   boost::shared_ptr<FilebaseNode> ref = getRef(path);
   if (!ref)
   {
      return invalidPathError(path, ERROR_LOCATION);
   }

   // find the parent of the node to remove
   boost::shared_ptr<FilebaseContainerNode> parent =
         boost::dynamic_pointer_cast<FilebaseContainerNode>(ref->parent());
   if (!parent)
   {
      return core::Error(core::json::errc::ExecutionError, ERROR_LOCATION);
   }

   parent->removeChild(leafName(path));
   return core::Success();
}

boost::shared_ptr<FilebaseNode> Filebase::getRef(const std::string& path)
{
   // split the ref "/foo/bar/baz" to ["foo", "bar", "baz"]
   std::vector<std::string> nodePath;
   boost::algorithm::split(nodePath, path, boost::is_any_of("/"));

   // start at the root
   boost::shared_ptr<FilebaseNode> current = root_;
   boost::shared_ptr<FilebaseContainerNode> container;

   // iterate over all the parts of the path except the last
   for (unsigned i = 0; i < nodePath.size() - 1; i++)
   {
      // this needs to be a container node to proceed
      container = boost::dynamic_pointer_cast<FilebaseContainerNode>(current);
      if (!container)
      {
         return container;
      }

      current = container->getChild(nodePath[i]);

      // child with given name does not exist; stop here
      if (!current)
      {
         return current;
      }
   }

   // return the node requested
   container = boost::dynamic_pointer_cast<FilebaseContainerNode>(current);
   if (container)
   {
      return container->getChild(nodePath[nodePath.size() - 1]);
   }
   return boost::shared_ptr<FilebaseNode>();
}

void Filebase::createValue(const std::string& path, core::json::Value value)
{
   std::vector<std::string> nodePath;
   boost::algorithm::split(nodePath, path, boost::is_any_of("/"));
   boost::shared_ptr<FilebaseNode> current = root_;
   boost::shared_ptr<FilebaseContainerNode> container;
   for (unsigned i = 0; i < nodePath.size() - 1; i++)
   {
      container = boost::dynamic_pointer_cast<FilebaseContainerNode>(current);
      if (!container)
      {
         // TODO: this is an error; it implies that we're attempting to store
         // a value as a descendent of a value
         return;
      }

      // create a container at this location if we don't already have one
      current = container->getChild(nodePath[i]);
      if (!current)
      {
         boost::shared_ptr<FilebaseContainerNode> newContainer =
               boost::make_shared<FilebaseContainerNode>(container);
         container->addChild(nodePath[i], newContainer);
         current = newContainer;
      }
   }

   // add a child at the leaf node
   container = boost::dynamic_pointer_cast<FilebaseContainerNode>(current);
   if (container)
   {
      container->addChild(nodePath[nodePath.size() - 1],
            nodeFromValue(current, value));
   }
}

// recursively create a filebase heirarchy from a JSON heirarchy
boost::shared_ptr<FilebaseNode> Filebase::nodeFromValue(
      boost::shared_ptr<FilebaseNode> parent,
      core::json::Value value)
{
   if (value.type() == core::json::ObjectType)
   {
      boost::shared_ptr<FilebaseContainerNode> node =
            boost::make_shared<FilebaseContainerNode>(parent);
      core::json::Object& obj = value.get_obj();
      for (core::json::Object::iterator it = obj.begin();
           it != obj.end();
           it++)
      {
         node->addChild(it->first, nodeFromValue(node, it->second));
      }
      return boost::static_pointer_cast<FilebaseNode>(node);
   }

   return boost::make_shared<FilebaseValueNode>(parent, value);
}


core::json::Value Filebase::get(const std::string& path)
{
   boost::shared_ptr<FilebaseNode> ref = getRef(path);
   if (ref)
   {
      return ref->dataSnapshot();
   }
   return core::json::Value();
}

void Filebase::addEventListener(const std::string& path,
                                EventType type,
                                boost::shared_ptr<FilebaseEventListener>
                                   listener)
{
   boost::shared_ptr<FilebaseNode> ref = getRef(path);
   if (ref)
   {
      ref->addEventListener(type, listener);
   }
}

}
