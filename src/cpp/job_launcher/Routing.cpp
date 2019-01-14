/*
 * Routing.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#include <launcher/Routing.hpp>

#include <boost/asio.hpp>
#include <boost/algorithm/string.hpp>
#include <boost/bind.hpp>
#include <boost/foreach.hpp>

#include <core/http/Util.hpp>
#include <core/Thread.hpp>

namespace rstudio {
namespace job_launcher {

using namespace rstudio::core;
using namespace rstudio::core::http;
namespace json = core::rapid_json;

RoutingConnectionContext::RoutingConnectionContext(
         const boost::shared_ptr<core::http::AsyncConnection>& connection,
         const LauncherUser& user,
      uint64_t id, std::atomic<unsigned int>& connectionCount):
   ConnectionContext(connection),
   connectionCount_(connectionCount),
   user_(user),
   id_(id)
{
  // increment connection counter
  connectionCount_.fetch_add(1);
}

RoutingConnectionContext::~RoutingConnectionContext()
{
  // decrement connection counter
  connectionCount_.fetch_sub(1);
}

void PathParams::insert(const std::string& key,
                        const std::string& value)
{
   params_.insert(std::make_pair(key, value));
}

std::string PathParams::getParam(const std::string& key) const
{
   PathParamsMap::const_iterator iter = params_.find(key);
   if (iter == params_.end()) return std::string();

   return iter->second;
}

bool RestUri::requestUriMatches(const RestUri& requestUri,
                                PathParams* pOutParams) const
{
   if (requestUri.segments_.size() != segments_.size() || requestUri.method_ != method_) return false;

   for (size_t i = 0; i < requestUri.segments_.size(); ++i)
   {
      const RestUriSegment& requestSegment = requestUri.segments_.at(i);
      const RestUriSegment& ourSegment = segments_.at(i);

      // only check that the static portions of the uri match
      if (!ourSegment.isUriParam())
      {
         if (!boost::iequals(requestSegment.segment(), ourSegment.segment()))
            return false;
      }
      else
      {
         // if this is a variable, create a new entry in PathParams to hold it
         pOutParams->insert(ourSegment.paramName(), requestSegment.segment());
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

// note return value is dumbed down to AsyncRestUriHandlerFunction in both static and dynamic cases
// this allows the caller to not have to care about what type of URI the incoming request is
bool RestUriHandlers::handlerFor(const std::string& method,
                                 const std::string& uri,
                                 int version,
                                 RestUri* pUri,
                                 AsyncRestUriHandlerFunction* pHandler) const
{
   // check for the endpoint handler in the static endpoints map first
   std::string mapKey = method + "." + uri;
   boost::algorithm::to_lower(mapKey);
   StaticEndpointMap::const_iterator staticIter = staticEndpoints_.find(mapKey);
   if (staticIter != staticEndpoints_.end())
   {
      const std::vector<StaticRestUriHandler>& handlers = staticIter->second;
      return getHandlerForVersion(handlers, version, pUri, pHandler);
   }

   // no static handler is registered for the request, so find a dynamic one
   RestUri requestUri(uri, method);
   int numSegments = requestUri.uriSegments().size();
   DynamicEndpointMap::const_iterator dynamicIter = dynamicEndpoints_.find(numSegments);
   if (dynamicIter == dynamicEndpoints_.end())
      return false;

   const SegmentMap& map = dynamicIter->second;
   PathParams params;
   BOOST_FOREACH(const SegmentMap::value_type& pair, map)
   {
      const RestUri& registeredUri = pair.first;
      if (registeredUri.requestUriMatches(requestUri, &params))
      {
         const std::vector<DynamicRestUriHandler>& handlers = pair.second;

         AsyncDynamicRestUriHandlerFunction func;
         bool found = getHandlerForVersion(handlers, version, pUri, &func);
         if (found)
         {
            // bind path params to the function invocation
            *pHandler = boost::bind(func, _1, params);
         }

         return found;
      }
   }

   // if we still haven't found an appropriate handler, return failure
   return false;
}

template <typename T>
bool RestUriHandlers::getHandlerForVersion(const std::vector<RestUriHandler<T> >& handlers,
                                           int version,
                                           RestUri* pUri,
                                           T* pHandler) const
{
   *pUri = handlers.back().uri();

   if (version == 0 || handlers.back().handler().versionNumber() < version)
   {
      // return latest version of endpoint handler
      *pHandler = handlers.back().handler().endpointHandler();
      return true;
   }

   BOOST_FOREACH(const RestUriHandler<T>& handler, handlers)
   {
      if (handler.handler().versionNumber() == version)
      {
         *pHandler = handler.handler().endpointHandler();
         return true;
      }
   }

   return false;
}

void RestUriHandlers::addStatic(const StaticRestUriHandler& handler)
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
      std::vector<StaticRestUriHandler> uriHandlers;
      uriHandlers.push_back(handler);
      staticEndpoints_.insert(std::make_pair(mapKey, uriHandlers));
   }
   else
   {
      // modify existing endpoint list in-place
      std::vector<StaticRestUriHandler>& uriHandlers = iter->second;
      uriHandlers.push_back(handler);
      std::sort(uriHandlers.begin(), uriHandlers.end());
   }
}

void RestUriHandlers::addDynamic(const DynamicRestUriHandler& handler)
{
   // separate implementation than static, since there are variables in play in the path
   // we first break up the uri into segment sizes and store each segment size separately
   // then, each uri is looped over linearly to find a match
   int segments = handler.uri().uriSegments().size();

   DynamicEndpointMap::iterator iter = dynamicEndpoints_.find(segments);
   if (iter == dynamicEndpoints_.end())
   {
      // create new segment map
      SegmentMap map;
      std::vector<DynamicRestUriHandler> handlers;
      handlers.push_back(handler);
      map.insert(std::make_pair(handler.uri(), handlers));
      dynamicEndpoints_.insert(std::make_pair(segments, map));
   }
   else
   {
      // modify existing segment map
      SegmentMap& map = iter->second;
      SegmentMap::iterator segmentIter = map.find(handler.uri());
      if (segmentIter == map.end())
      {
         // create new list of handlers
         std::vector<DynamicRestUriHandler> handlers;
         handlers.push_back(handler);
         map.insert(std::make_pair(handler.uri(), handlers));
      }
      else
      {
         // modify handlers in-place
         std::vector<DynamicRestUriHandler>& handlers = segmentIter->second;
         handlers.push_back(handler);
      }
   }
}


} // namespace job_launcher
} // namespace rstudio
