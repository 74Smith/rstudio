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

#include <atomic>
#include <queue>

#include <boost/enable_shared_from_this.hpp>
#include <boost/thread/mutex.hpp>

#include <core/http/Response.hpp>
#include <core/http/AsyncUriHandler.hpp>
#include <core/json/RapidJsonRpc.hpp>

namespace rstudio {
namespace spawner {

namespace json = core::rapid_json;

// connection context which stores information about the connection in addition
// to the connetion pointer itself. used for invocation of all rest uris
class ConnectionContext : public boost::enable_shared_from_this<ConnectionContext>
{
public:
   ConnectionContext(const boost::shared_ptr<core::http::AsyncConnection>& connection,
                     const std::string& user, uint64_t id, std::atomic<unsigned int>& connectionCount);

   ~ConnectionContext();

   boost::shared_ptr<core::http::AsyncConnection> connection() const { return connection_; }
   const std::string& user() const { return user_; }
   uint64_t id() const { return id_; }

   void setConnectionClosedCallback(boost::function<void(void)> onClose);

   void writeStreamResponse(const json::Value& response, int statusCode,
                            const std::string& contentType = "application/json");

   void writeStreamResponse(const std::string& output, int statusCode,
                            const std::string& contentType = "text/plain");

   void endStream();

private:
   enum class WriteState
   {
      Initial = 0,
      SendingHeaders = 1,
      HeadersSent = 2,
      SendingLastChunk = 3,
      LastChunkSent = 4
   };

   boost::shared_ptr<core::http::AsyncConnection> connection_;
   std::string user_;
   uint64_t id_;
   std::atomic<unsigned int>& connectionCount_;
   std::atomic<bool> closed_;
   WriteState writeState_;
   boost::function<void(void)> onClose_;
   char readBuff_[1];

   // write synchronoization
   // necessary for streaming writes
   boost::mutex mutex_;
   std::queue<std::string> writeBuffer_;

   void onRead(const boost::system::error_code& ec, size_t read);
   void onWrite(const boost::system::error_code& ec);
   void writeNext(const boost::unique_lock<boost::mutex>& lock);

   void writeStreamResponseImpl(const std::string& rawData, int statusCode = core::http::status::Ok,
                                const std::string& contentType = "");
};

// Path Param storage for an incoming request
class PathParams
{
public:
   void insert(const std::string& key, const std::string& value);
   std::string getParam(const std::string& key) const;
   size_t size() const { return params_.size(); }

private:
   typedef std::map<std::string, std::string> PathParamsMap;
   PathParamsMap params_;
};



// base rest uri handler. used in the static case and also used to generically refer to any
// rest uri handler function
typedef
boost::function<void(boost::shared_ptr<ConnectionContext>)> AsyncRestUriHandlerFunction;

// dynamic rest uri handler. used for dynamic endpoints which contain variables
typedef boost::function<void(boost::shared_ptr<ConnectionContext>,
                             const PathParams&)> AsyncDynamicRestUriHandlerFunction;

// a uri handler for a specific version of an endpoint
template <typename T>
class VersionedEndpointHandler
{
public:
   VersionedEndpointHandler(int versionNumber, T endpointHandler)
      : versionNumber_(versionNumber), endpointHandler_(endpointHandler) {}

   int versionNumber() const { return versionNumber_; }
   T endpointHandler() const { return endpointHandler_; }

   // comparison operator for sorting
   bool operator < (const VersionedEndpointHandler& other) const
   {
      return versionNumber_ < other.versionNumber_;
   }

private:
   int versionNumber_;
   T endpointHandler_;
};

// verioned uri handler typedefs
typedef VersionedEndpointHandler<AsyncRestUriHandlerFunction> StaticVersionedEndpointHandler;
typedef VersionedEndpointHandler<AsyncDynamicRestUriHandlerFunction> DynamicVersionedEndpointHandler;

// represents a segment of a path
// for example, the path /one/two/three has 3 segments
class RestUriSegment
{
public:
   RestUriSegment(const std::string& uriSegment) : segment_(uriSegment)
   {
      // check for variables in form {ABC}
      boost::regex re("{([\\S]+)}");
      boost::smatch matches ;
      isUriParam_ = boost::regex_match(uriSegment, matches, re);
      paramName_ = matches[1];
   }

   const std::string& segment() const { return segment_; }
   bool isUriParam() const { return isUriParam_; }
   const std::string& paramName() const { return paramName_; }

private:
   std::string segment_;
   bool isUriParam_;
   std::string paramName_;
};

// represents a rest uri, a combination of a path and a method
class RestUri
{
public:
   RestUri(const std::string& uri, const std::string& method) :
      uri_(uri), method_(method), containsUriParams_(false) { parseUriSegments(uri); }

   // comparison operator to allow us to use this class as a map key
   bool operator < (const RestUri& other) const { return uri_ < other.uri_; }

   // returns whether a request uri matches this RestUri object
   bool requestUriMatches(const RestUri& requestUri, PathParams* pOutParams) const;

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

// represents a rest uri handler, a versioned handler for a specific rest uri
template <typename T>
class RestUriHandler
{
public:
   RestUriHandler(const RestUri& uri, const VersionedEndpointHandler<T>& handler)
      : uri_(uri), handler_(handler) {}

   const RestUri uri() const { return uri_; }
   const VersionedEndpointHandler<T> handler() const { return handler_; }

   bool operator < (const RestUriHandler& other) const { return this->handler_ < other.handler_; }

private:
   RestUri uri_;
   VersionedEndpointHandler<T> handler_;
};

// rest uri handler typedefs
typedef RestUriHandler<AsyncRestUriHandlerFunction> StaticRestUriHandler;
typedef RestUriHandler<AsyncDynamicRestUriHandlerFunction> DynamicRestUriHandler;

// container class for storing multiple uri handlers and routing an incoming
// request to the correct handler
class RestUriHandlers : boost::noncopyable
{
public:
   // adds a uri handler to this collection
   void addStatic(const StaticRestUriHandler& handler);
   void addDynamic(const DynamicRestUriHandler& handler);

   // returns the Uri Handler for the given method and uri
   // if none is found, an empty function is returned
   // you MUST check for an empty function, or crashes are likely
   // the return value looks like a regular static handler as that is the lowest common denominator
   // the actual function implementation varies between static/dynamic handlers
   AsyncRestUriHandlerFunction
   handlerFor(const std::string& method, const std::string& uri, int version) const;

private:
   template <typename T>
   T getHandlerForVersion(const std::vector<RestUriHandler<T> >& handlers, int version) const;

   // on thread-safety of this container
   // we only perform concurrent reads, which is thread-safe
   // writes are ONLY done during (single-threaded) initialization
   typedef std::map<std::string, std::vector<StaticRestUriHandler> > StaticEndpointMap;
   StaticEndpointMap staticEndpoints_;

   // thread-safety as above
   // this map is a little tricky. the flow is as follows
   // give me map of all structures keyed by uri for a given path segment size
   // interate the map to find the matching uri schema
   // then pull out the correct handler based on the desired version
   // this makes searching for the correct URI faster than regular linear search
   // due to partioning based on path segment size
   typedef std::map<RestUri, std::vector<DynamicRestUriHandler> > SegmentMap;
   typedef std::map<int, SegmentMap> DynamicEndpointMap;
   DynamicEndpointMap dynamicEndpoints_;
};

} // namespace spawner
} // namespace rstudio

#endif // end SPAWNER_ROUTING_HPP
