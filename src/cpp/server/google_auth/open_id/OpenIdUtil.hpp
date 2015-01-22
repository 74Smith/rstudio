/*
 * OpenIdUtil.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#ifndef SERVER_ADDINS_GOOGLE_AUTH_OPEN_ID_UTIL_HPP
#define SERVER_ADDINS_GOOGLE_AUTH_OPEN_ID_UTIL_HPP

#include <string>
#include <list>
#include <map>

#include <boost/utility.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>

#include <core/BoostThread.hpp>
#include <core/http/URL.hpp>
#include <core/http/Util.hpp>

#include "OpenIdAssociation.hpp"

namespace rstudio {
namespace core {   
   class Error;
   namespace http {
      class Request;
      class Response;
   }
}
}

namespace rstudio {
namespace server {
namespace google_auth {
namespace open_id {
  
// endpoints and endpoint cache
class Endpoint
{
public:
   Endpoint() {}
   Endpoint(const core::http::URL& url,
            const boost::posix_time::ptime& expiresAt)
      :  url_(url), 
         expiresAt_(expiresAt)
   {
   }
   
   // COPYING: via compiler
   
   bool empty() const { return url().isValid(); }
   bool expired() const 
   {
      return boost::posix_time::second_clock::universal_time() >= expiresAt_;
   }
   
   const core::http::URL& url() const { return url_; }
   
private:
   core::http::URL url_;
   boost::posix_time::ptime expiresAt_ ;
};  

// singleton
class EndpointCache;
EndpointCache& endpointCache();

class EndpointCache : boost::noncopyable
{
private:
   // singleton
   EndpointCache() {} 
   friend EndpointCache& endpointCache();
   
public:
   bool lookup(const core::http::URL& opIdentifierURL,
               Endpoint* pEndpoint);
   void add(const core::http::URL& opIdentifierURL, const Endpoint& endpoint);
   void remove(const core::http::URL& opIdentifierURL);
   
private:   
   boost::mutex mutex_;
   typedef std::map<core::http::URL,Endpoint> EndpointMap;
   EndpointMap endpoints_;
};
   

class AssociationCache;  
AssociationCache& associationCache();
   
class AssociationCache
{
public:
   typedef std::pair<core::http::URL,Association> AssociationEntry;
   
private:
   // singleton
   AssociationCache() {}
   friend AssociationCache& associationCache();
   
public:
   bool lookup(const core::http::URL& endpointURL,
               const boost::posix_time::time_duration& requiredFreshness,
               Association* pAssociation);
   
   bool lookup(const core::http::URL& endpointURL,
               const std::string& assocHandle,
               Association* pAssociation);
   
   void add(const core::http::URL& endpointURL,
            const Association& assocation);
   
   void remove(const core::http::URL& endpointURL,
               const std::string& assocHandle);
   
private:
   void removeExpired();
   
private:
   boost::mutex mutex_;
   typedef std::list<AssociationEntry> AssociationEntries;
   AssociationEntries associations_;
};
   

void extractKeyValueMessage(const std::string& message,
                            core::http::Fields* pFields);
      
} // namespace open_id
} // namespace google_auth
} // namespace server
} // namespace rstudio

#endif // SERVER_ADDINS_GOOGLE_AUTH_OPEN_ID_UTIL_HPP


