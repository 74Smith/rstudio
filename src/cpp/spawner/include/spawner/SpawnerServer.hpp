/*
 * SpawnerServer.hpp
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

#ifndef SPAWNER_SERVER_HPP
#define SPAWNER_SERVER_HPP

#include <boost/utility.hpp>

#include <boost/asio/signal_set.hpp>

#include <core/http/AsyncConnection.hpp>
#include <core/http/AsyncUriHandler.hpp>
#include <core/http/LocalStreamAsyncServer.hpp>

namespace rstudio {

namespace core {
   class Error;
}

namespace spawner {

struct VersionedEndpointHandler
{
   VersionedEndpointHandler(int versionNumber, core::http::AsyncUriHandlerFunction endpointHandler)
      : VersionNumber(versionNumber), EndpointHandler(endpointHandler) {}

   int VersionNumber;
   core::http::AsyncUriHandlerFunction EndpointHandler;

   // comparison operator for sorting
   bool operator < (const VersionedEndpointHandler& other) const
   {
      return VersionNumber < other.VersionNumber;
   }
};

struct RestUriSegment
{
   RestUriSegment(const std::string& uriSegment)
   {
      // check for variables in form {ABC}
      boost::regex re("({[\\S]+})");
      boost::smatch matches ;
      IsUriParam = boost::regex_match(uriSegment, matches, re);
   }

   std::string Segment;
   bool IsUriParam;
};

class RestUri
{
public:
   RestUri(const std::string& uri, const std::string& method) :
      uri_(uri), method_(method), containsUriParams_(false)
   {
      // parse uri into segments
      parseUriSegments(uri);
   }

   const std::string& uri() const { return uri_;}
   const std::string& method() const { return method_; }
   const std::vector<RestUriSegment>& uriSegments() const { return segments_; }
   const bool containsUriParams() const { return containsUriParams_; }

private:
   void parseUriSegments(const std::string& uri)
   {
      std::vector<std::string> parts;
      boost::algorithm::split(parts, uri, boost::is_any_of("/"));

      BOOST_FOREACH(const std::string& part, parts)
      {
         segments_.push_back(RestUriSegment(part));
         if (segments_.back().IsUriParam)
            containsUriParams_ = true;
      }
   }

   std::string uri_;
   std::string method_;
   std::vector<RestUriSegment> segments_;
   bool containsUriParams_;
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

class RestUriHandlers
{
public:
   void add(const RestUriHandler& handler)
   {
      if (!handler.uri().containsUriParams())
         addStaticUriHandler(handler);
      else
         addDynamicUriHandler(handler);
   }

   core::http::AsyncUriHandlerFunction handlerFor(const std::string& method, const std::string& uri, int version) const
   {
      // check for the endpoint handler in the static endpoints map first
      std::string mapKey = method + "." + uri;
      StaticEndpointMap::const_iterator iter = staticEndpoints_.find(mapKey);
      if (iter != staticEndpoints_.end())
      {
         // return the correct version of the endpoint
         const std::vector<RestUriHandler>& handlers = iter->second;
         if (version == 0 || handlers.back().handler().VersionNumber < version)
            return handlers.back().handler().EndpointHandler; // return latest version of endpoint handler

         BOOST_FOREACH(const RestUriHandler& handler, handlers)
         {
            if (handler.handler().VersionNumber == version)
               return handler.handler().EndpointHandler;
         }
      }
      // no static handler is registered for the request, so find a dynamic one


      // if we still haven't found an appropriate handler, return an empty one
      return core::http::AsyncUriHandlerFunction();
   }

private:
   void addStaticUriHandler(const RestUriHandler& handler)
   {
      // this is achieved by doing a very simple map looking on the endpoint itself
      // this is not possible when path parameters are involved, so statc and dynamic
      // implementations are separated out

      // construct the endpoint key by concatting the method and endpoint
      std::string mapKey = handler.uri().method() + "." + handler.uri().uri();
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

   void addDynamicUriHandler(const RestUriHandler& handler)
   {

   }

   // on thread-safety of this container
   // we only perform concurrent reads, which is thread-safe
   // writes are ONLY done during (single-threaded) initialization
   typedef std::map<std::string, std::vector<RestUriHandler> > StaticEndpointMap;
   StaticEndpointMap staticEndpoints_;
};

// singleton
class Server;
Server& server();

// server
class Server : boost::noncopyable
{
private:
   Server();
   friend Server& server();
public:
   virtual ~Server() {}

   core::Error init();
   core::Error run();
   void waitUntilStopped();
   boost::asio::io_service& ioService() { return httpServer_->ioService(); }

private:
   void stopServer();
   void addTerminationSignal(int sig);
   void handleTerminationSignal(const boost::system::error_code& ec, int signal);

   // used to register new REST API endpoints
   void registerEndpoint(const std::string& method, const std::string& endpoint,
                         core::http::AsyncUriHandlerFunction handler, int versionNumber = 1);

   // wrapper callback that performs root-level REST operations before invoking
   // callback specified in call to registerEndpoint
   void onApiRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection);

   bool checkForTimeout();
   void recordLastRequestTime();
   boost::posix_time::ptime now();

private:
   enum ServerType { UnixServerType, TCPServerType };

   std::string ipAddress_;
   std::string port_;
   boost::shared_ptr<core::http::AsyncServer> httpServer_;
   boost::shared_ptr<boost::asio::signal_set> terminationSignalSet_;
   boost::posix_time::ptime lastRequestTime_;
   enum ServerType serverType_;
   bool running_;
   RestUriHandlers uriHandlers_;
};


} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_SERVER_HPP
