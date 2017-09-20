/*
 * Routing.cpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#include <boost/algorithm/string.hpp>
#include <boost/foreach.hpp>

#include <spawner/Routing.hpp>

namespace rstudio {
namespace spawner {


bool RestUri::requestUriMatches(const RestUri& requestUri) const
{
   if (requestUri.segments_.size() != segments_.size()) return false;

   for (size_t i = 0; i < requestUri.segments_.size(); ++i)
   {
      const RestUriSegment& requestSegment = requestUri.segments_.at(i);
      const RestUriSegment& ourSegment = segments_.at(i);

      // we currently do not support variable types in the uri
      // if the current segment is a variable, we always accept
      // whatever the current request segment is
      //
      // only check that the static portions of the uri match
      if (!ourSegment.isUriParam())
      {
         if (requestSegment.segment() != ourSegment.segment())
            return false;
      }
   }

   return true;
}

void RestUri::parseUriSegments(const std::string& uri)
{
   std::vector<std::string> parts;
   boost::algorithm::split(parts, uri, boost::is_any_of("/"));

   BOOST_FOREACH(const std::string& part, parts)
   {
      if (part.empty()) continue;
      segments_.push_back(RestUriSegment(part));

      if (segments_.back().isUriParam())
         containsUriParams_ = true;
   }
}

void RestUriHandlers::add(const RestUriHandler& handler)
{
   if (!handler.uri().containsUriParams())
      addStaticUriHandler(handler);
   else
      addDynamicUriHandler(handler);
}

core::http::AsyncUriHandlerFunction
RestUriHandlers::handlerFor(const std::string& method, const std::string& uri, int version) const
{
   // check for the endpoint handler in the static endpoints map first
   std::string mapKey = method + "." + uri;
   boost::algorithm::to_lower(mapKey);
   StaticEndpointMap::const_iterator staticIter = staticEndpoints_.find(mapKey);
   if (staticIter != staticEndpoints_.end())
   {
      const std::vector<RestUriHandler>& handlers = staticIter->second;
      return getHandlerForVersion(handlers, version);
   }

   // no static handler is registered for the request, so find a dynamic one
   RestUri requestUri(uri, method);
   int numSegments = requestUri.uriSegments().size();
   DynamicEndpointMap::const_iterator dynamicIter = dynamicEndpoints_.find(numSegments);
   if (dynamicIter == dynamicEndpoints_.end()) return core::http::AsyncUriHandlerFunction();

   const SegmentMap& map = dynamicIter->second;
   BOOST_FOREACH(const SegmentMap::value_type& pair, map)
   {
      const RestUri& registeredUri = pair.first;
      if (registeredUri.requestUriMatches(requestUri))
      {
         const std::vector<RestUriHandler>& handlers = pair.second;
         return getHandlerForVersion(handlers, version);
      }
   }

   // if we still haven't found an appropriate handler, return an empty one
   return core::http::AsyncUriHandlerFunction();
}

core::http::AsyncUriHandlerFunction
RestUriHandlers::getHandlerForVersion(const std::vector<RestUriHandler>& handlers, int version) const
{
   if (version == 0 || handlers.back().handler().versionNumber() < version)
      return handlers.back().handler().endpointHandler(); // return latest version of endpoint handler

   BOOST_FOREACH(const RestUriHandler& handler, handlers)
   {
      if (handler.handler().versionNumber() == version)
         return handler.handler().endpointHandler();
   }

   return core::http::AsyncUriHandlerFunction();
}

void RestUriHandlers::addStaticUriHandler(const RestUriHandler& handler)
{
   // this is achieved by doing a very simple map looking on the endpoint itself
   // this is not possible when path parameters are involved, so statc and dynamic
   // implementations are separated out

   // construct the endpoint key by concatting the method and endpoint
   std::string mapKey = handler.uri().method() + "." + handler.uri().uri();
   boost::algorithm::to_lower(mapKey);
   StaticEndpointMap::iterator iter = staticEndpoints_.find(mapKey);
   if (iter == staticEndpoints_.end())
   {
      // create new list of RestUriHandlers
      std::vector<RestUriHandler> uriHandlers;
      uriHandlers.push_back(handler);

      // insert new list
      staticEndpoints_.insert(std::make_pair(mapKey, uriHandlers));
   }
   else
   {
      // modify existing endpoint list in-place
      std::vector<RestUriHandler>& uriHandlers = iter->second;
      uriHandlers.push_back(handler);
      std::sort(uriHandlers.begin(), uriHandlers.end());
   }
}

void RestUriHandlers::addDynamicUriHandler(const RestUriHandler& handler)
{
   int segments = handler.uri().uriSegments().size();

   DynamicEndpointMap::iterator iter = dynamicEndpoints_.find(segments);
   if (iter == dynamicEndpoints_.end())
   {
      SegmentMap map;
      std::vector<RestUriHandler> handlers;
      handlers.push_back(handler);
      map.insert(std::make_pair(handler.uri(), handlers));
      dynamicEndpoints_.insert(std::make_pair(segments, map));
   }
   else
   {
      SegmentMap& map = iter->second;
      SegmentMap::iterator segmentIter = map.find(handler.uri());
      if (segmentIter == map.end())
      {
         std::vector<RestUriHandler> handlers;
         handlers.push_back(handler);
         map.insert(std::make_pair(handler.uri(), handlers));
      }
      else
      {
         std::vector<RestUriHandler>& handlers = segmentIter->second;
         handlers.push_back(handler);
      }
   }
}


} // namespace spawner
} // namespace rstudio
