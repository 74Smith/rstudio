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
namespace filebase {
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

std::string parentPath(const std::string& path)
{
   size_t idx = path.find_last_of('/');
   if (idx == std::string::npos)
   {
      return path;
   }
   return path.substr(0, idx);
}

bool isEmpty(const std::string& input)
{
   return input.empty();
}

std::vector<std::string> splitPath(const std::string& path)
{
   // split the path into segments
   std::vector<std::string> nodePath;
   boost::algorithm::split(nodePath, path, boost::is_any_of("/"));

   // remove empty segments -- otherwise e.g. "foo/bar" becomes "foo", "bar"
   // but "/" becomes "", ""
   nodePath.erase(std::remove_if(nodePath.begin(), nodePath.end(), isEmpty),
                  nodePath.end());
   return nodePath;
}

bool listenerKeyMatches(const std::string &key, 
                        boost::shared_ptr<FilebaseEventListener> listener)
{
   return listener->key() == key;
}

} // anonymous namespace

Filebase::Filebase() :
   root_(boost::make_shared<FilebaseContainerNode>(
            "", boost::shared_ptr<FilebaseContainerNode>(), this))
{

}

core::Error Filebase::setValue(const std::string& path, core::json::Value val)
{
   boost::shared_ptr<FilebaseNode> node = getRef(path);

   // if the value doesn't exist yet, create it and return
   if (!node || node == root_)
   {
      createValue(path, val);
      return core::Success();
   }

   // the value does exist; we need to set it and reconcile it with any
   // existing data at the path
   boost::shared_ptr<FilebaseNode> parent = root_;
   if (!path.empty())
   {
      parent = getRef(parentPath(path));
   }
   boost::shared_ptr<FilebaseContainerNode> parentNode =
         boost::dynamic_pointer_cast<FilebaseContainerNode>(parent);
   if (parentNode)
   {
      boost::shared_ptr<FilebaseNode> newNode = nodeFromValue(leafName(path),
                                                              parentNode, val);
      return parentNode->replaceChild(leafName(path), newNode);
   }

   // TODO: what if a node that previously contained a simple value is being
   // set to a complex one?
   return core::Success();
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
   std::vector<std::string> nodePath = splitPath(path);
   if (nodePath.size() == 0)
      return root_;

   // start at the root
   boost::shared_ptr<FilebaseNode> current = root_;
   boost::shared_ptr<FilebaseContainerNode> container;

   // iterate over all the parts of the path except the last
   if (nodePath.size() > 0)
   {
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
   std::vector<std::string> nodePath = splitPath(path);
   boost::shared_ptr<FilebaseNode> current = root_;
   boost::shared_ptr<FilebaseContainerNode> container;

   // create any empty containers required to host this value
   if (nodePath.size() > 0)
   {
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
                  boost::make_shared<FilebaseContainerNode>(nodePath[i],
                                                            container, this);
            container->addChild(nodePath[i], newContainer);
            current = newContainer;
         }
      }
   }

   // add the value itself
   container = boost::dynamic_pointer_cast<FilebaseContainerNode>(current);
   if (nodePath.size() > 0)
   {
      std::string nodeName = nodePath[nodePath.size() - 1];
      if (!container && nodePath.size() > 1)
      {
         // if this is a value node, it needs to be replaced with a container
         // node
         boost::shared_ptr<FilebaseContainerNode> parent =
               boost::dynamic_pointer_cast<FilebaseContainerNode>(
                  current->parent());
         if (!parent)
         {
            // should never happen unless we're at the root (a parent should
            // always be a container!)
            return;
         }
         // replace the value node with a new container node
         container = boost::make_shared<FilebaseContainerNode>(
                  nodePath[nodePath.size() - 2], parent, this);
         container->addChild(nodeName, nodeFromValue(nodeName, current, value));
         parent->replaceChild(nodePath[nodePath.size() - 2],
               container);
      }
      else
      {
         container->addChild(nodeName, nodeFromValue(nodeName, current, value));
      }
   }
   else
   {
      root_ = boost::dynamic_pointer_cast<FilebaseContainerNode>(
               nodeFromValue("", boost::shared_ptr<FilebaseContainerNode>(),
                             value));
   }
}

// recursively create a filebase heirarchy from a JSON heirarchy
boost::shared_ptr<FilebaseNode> Filebase::nodeFromValue(
      const std::string& key,
      boost::shared_ptr<FilebaseNode> parent,
      core::json::Value value)
{
   if (value.type() == core::json::ObjectType)
   {
      boost::shared_ptr<FilebaseContainerNode> node =
            boost::make_shared<FilebaseContainerNode>(key, parent, this);
      core::json::Object& obj = value.get_obj();
      for (core::json::Object::iterator it = obj.begin();
           it != obj.end();
           it++)
      {
         node->addChild(it->first, nodeFromValue(it->first, node, it->second));
      }
      return boost::static_pointer_cast<FilebaseNode>(node);
   }

   return boost::make_shared<FilebaseValueNode>(key, parent, this, value);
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

core::Error Filebase::addEventListener(
      const std::string& path,
      bool newValues,
      boost::shared_ptr<FilebaseEventListener> listener)
{
   // if the caller is requesting a value listener on the special virtual path
   // .info/connected, just fire it right away (we don't support offline mode)
   if (path == "/.info/connected") {
      listener->fire("connected", true);
      return core::Success();
   }

   // find the path being requested
   boost::shared_ptr<FilebaseNode> ref = getRef(path);

   // if there's no node at the given path yet, create an empty one
   if (!ref)
   {
      createValue(path, core::json::Value());
      ref = getRef(path);
   }
   if (!ref)
      return invalidPathError(path, ERROR_LOCATION);

   // ensure we have a vector of listeners for this path
   ListenerRegs::iterator it = listeners_.find(ref->path());
   if (it == listeners_.end()) 
   {
      listeners_[ref->path()] = 
         std::vector<boost::shared_ptr<FilebaseEventListener> >();
      it = listeners_.find(ref->path());
   }


   // add to listeners for this path
   it->second.push_back(listener);

   // if only interested in new values, don't fire for existing values below
   if (newValues)
   {
      return core::Success();
   }

   // fire value event right away
   if (listener->type() == Value)
   {
      listener->fire(ref->key(), ref->dataSnapshot(listener->startKey()));
   }

   // fire child_added events right away
   else if (listener->type() == ChildAdded)
   {
      boost::shared_ptr<FilebaseContainerNode> container =
            boost::dynamic_pointer_cast<FilebaseContainerNode>(ref);
      if (container)
      {
         std::vector<std::string> keys = container->getChildKeys(); 
         bool found = listener->startKey().empty();
         for (std::vector<std::string>::iterator key = keys.begin();
              key != keys.end(); key++)
         {
            if (!found && *key == listener->startKey())
               found = true;
            if (found) 
               listener->fire(*key, container->getChild(*key)->dataSnapshot());
         }
      }
   }

   return core::Success();
}

core::Error Filebase::removeEventListener(const std::string& path,
                                const std::string& key)
{
   boost::shared_ptr<FilebaseNode> ref = getRef(path);
   if (!ref)
      return core::Success();

   ListenerRegs::iterator it = listeners_.find(ref->path());
   if (it != listeners_.end()) 
   {
      it->second.erase(
            std::remove_if(it->second.begin(), it->second.end(), 
                           boost::bind(listenerKeyMatches, key, _1)),
            it->second.end());
   }
   return core::Success();
}


void Filebase::fireEvent(const std::string& path, EventType type, 
                         const std::string& key, core::json::Value data)
{
   ListenerRegs::iterator it = listeners_.find(path);
   if (it != listeners_.end()) 
   {
      for (std::vector<boost::shared_ptr<FilebaseEventListener> >::iterator l =
            it->second.begin(); 
           l != it->second.end();
           l++)
      {
         if ((*l)->type() == type) 
         {
            (*l)->fire(key, data);
         }
      }
   }
}

} // namespace filebase
} // namespace rstudio
