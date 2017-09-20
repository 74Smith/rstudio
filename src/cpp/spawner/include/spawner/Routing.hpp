/*
 * Routing.hpp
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

#ifndef SPAWNER_ROUTING_HPP
#define SPAWNER_ROUTING_HPP

#include <core/http/AsyncUriHandler.hpp>

namespace rstudio {
namespace spawner {

class VersionedEndpointHandler
{
public:
   VersionedEndpointHandler(int versionNumber, core::http::AsyncUriHandlerFunction endpointHandler)
      : versionNumber_(versionNumber), endpointHandler_(endpointHandler) {}

   int versionNumber() const { return versionNumber_; }
   core::http::AsyncUriHandlerFunction endpointHandler() const { return endpointHandler_; }

   // comparison operator for sorting
   bool operator < (const VersionedEndpointHandler& other) const
   {
      return versionNumber_ < other.versionNumber_;
   }

private:
   int versionNumber_;
   core::http::AsyncUriHandlerFunction endpointHandler_;
};

class RestUriSegment
{
public:
   RestUriSegment(const std::string& uriSegment) : segment_(boost::algorithm::to_lower_copy(uriSegment))
   {
      // check for variables in form {ABC}
      boost::regex re("({[\\S]+})");
      boost::smatch matches ;
      isUriParam_ = boost::regex_match(uriSegment, matches, re);
   }

   const std::string& segment() const { return segment_; }
   bool isUriParam() const { return isUriParam_; }

private:
   std::string segment_;
   bool isUriParam_;
};

class RestUri
{
public:
   RestUri(const std::string& uri, const std::string& method) :
      uri_(uri), method_(method), containsUriParams_(false) { parseUriSegments(uri); }

   // comparison operator to allow us to use this class as a map key
   bool operator < (const RestUri& other) const { return uri_ < other.uri_; }

   // returns whether a request uri matches this RestUri object
   bool requestUriMatches(const RestUri& requestUri) const;

   const std::string& uri() const { return uri_;}
   const std::string& method() const { return method_; }
   const bool containsUriParams() const { return containsUriParams_; }
   const std::vector<RestUriSegment>& uriSegments() const { return segments_; }

private:
   void parseUriSegments(const std::string& uri);

   std::string uri_;
   std::string method_;
   bool containsUriParams_;
   std::vector<RestUriSegment> segments_;
};

class RestUriHandler
{
public:
   RestUriHandler(const RestUri& uri, const VersionedEndpointHandler& handler)
      : uri_(uri), handler_(handler) {}

   const RestUri uri() const { return uri_; }
   const VersionedEndpointHandler handler() const { return handler_; }

   bool operator < (const RestUriHandler& other) const { return this->handler_ < other.handler_; }

private:
   RestUri uri_;
   VersionedEndpointHandler handler_;
};

class RestUriHandlers : boost::noncopyable
{
public:
   // adds a uri handler to this collection
   void add(const RestUriHandler& handler);

   // returns the Uri Handler for the given method and uri
   // if none is found, an empty function is returned
   // you MUST check for an empty function, or crashes are likely
   core::http::AsyncUriHandlerFunction
   handlerFor(const std::string& method, const std::string& uri, int version) const;

private:
   core::http::AsyncUriHandlerFunction
   getHandlerForVersion(const std::vector<RestUriHandler>& handlers, int version) const;

   void addStaticUriHandler(const RestUriHandler& handler);

   void addDynamicUriHandler(const RestUriHandler& handler);

   // on thread-safety of this container
   // we only perform concurrent reads, which is thread-safe
   // writes are ONLY done during (single-threaded) initialization
   typedef std::map<std::string, std::vector<RestUriHandler> > StaticEndpointMap;
   StaticEndpointMap staticEndpoints_;

   // thread-safety as above
   // this map is a little tricky. the flow is as follows
   // give me map of all structures keyed by uri for a given path segment size
   // interate the map to find the matching uri schema
   // then pull out the correct handler based on the desired version
   // this makes searching for the correct URI faster than o(n) due to partioning based on path segment size
   typedef std::map<RestUri, std::vector<RestUriHandler> > SegmentMap;
   typedef std::map<int, SegmentMap> DynamicEndpointMap;
   DynamicEndpointMap dynamicEndpoints_;
};

} // namespace spawner
} // namespace rstudio

#endif // end SPAWNER_ROUTING_HPP
