/*
 * SessionRoute.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#ifndef SESSION_ROUTE_HPP
#define SESSION_ROUTE_HPP

#include <string>

#include <core/http/Util.hpp>

#include <core/r_util/RSessionContext.hpp>

namespace rstudio {
namespace session {

struct SessionRoute
{
   SessionRoute(const core::r_util::SessionScope& scope,
                const std::string& node)
      : scope(scope), node(node)
   {
   }

   core::r_util::SessionScope scope;
   std::string node;

   bool empty() const { return node.empty(); }

   bool operator==(const SessionRoute &other) const {
      return scope == other.scope && node == other.node;
   }

   bool operator<(const SessionRoute &other) const {
       return scope < other.scope ||
              (scope == other.scope && node < other.node);
   }
};

inline std::string routeToString(const SessionRoute& route)
{
   using namespace rstudio::core;
   http::Fields fields;
   fields.push_back(std::make_pair("project", route.scope.project()));
   fields.push_back(std::make_pair("id", route.scope.id()));
   fields.push_back(std::make_pair("node", route.node));
   std::string str;
   http::util::buildQueryString(fields, &str);
   return str;
}

inline SessionRoute routeFromString(const std::string& route)
{
   using namespace rstudio::core;
   http::Fields fields;
   http::util::parseQueryString(route, &fields);

   r_util::SessionScope scope = r_util::SessionScope::fromProjectId(
                                  http::util::fieldValue(fields, "project"),
                                  http::util::fieldValue(fields, "id"));

   std::string node = http::util::fieldValue(fields, "node");

   return SessionRoute(scope, node);
}


}  // namespace session
}  // namespace rstudio

#endif // SESSION_ROUTE_HPP

