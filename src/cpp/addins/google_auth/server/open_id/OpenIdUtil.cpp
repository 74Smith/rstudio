/*
 * OpenIdUtil.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include "OpenIdUtil.hpp"

#include <algorithm>

#include <boost/regex.hpp>
#include <boost/lexical_cast.hpp>
#include <boost/tokenizer.hpp>
#include <boost/algorithm/string/trim.hpp>

#include <core/Error.hpp>
#include <core/Thread.hpp>

#include <core/http/URL.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/TcpIpBlockingClientSsl.hpp>

#include <core/system/Crypto.hpp>

#include "OpenIdAssociation.hpp"
#include "OpenIdErrorCategory.hpp"

using namespace core;

namespace server {
namespace addins {
namespace google_auth {
namespace open_id {

EndpointCache& endpointCache()
{
   static EndpointCache instance;
   return instance;
}

bool EndpointCache::lookup(const http::URL& opIdentifierURL, 
                           Endpoint* pEndpoint)
{
   LOCK_MUTEX(mutex_)
   {
      EndpointMap::const_iterator it = endpoints_.find(opIdentifierURL);
      
      // didn't find a match
      if (it == endpoints_.end())
      {
         return false;
      }
      
      // found a match but it has expired
      else if ( it->second.expired() )
      {
         endpoints_.erase(opIdentifierURL);
         return false;
      }
      
      // found a still valid match
      else
      {
         *pEndpoint = it->second;
         return true;
      }
   }
   END_LOCK_MUTEX
   
   // keep compiler happy
   return false;
}
   
void EndpointCache::add(const core::http::URL& opIdentifierURL, 
                        const Endpoint& endpoint)
{
   LOCK_MUTEX(mutex_)
   {
      endpoints_[opIdentifierURL] = endpoint;
   }
   END_LOCK_MUTEX
}
   
void EndpointCache::remove(const core::http::URL& opIdentifierURL)
{
   LOCK_MUTEX(mutex_)
   {
      if (endpoints_.find(opIdentifierURL) != endpoints_.end())
         endpoints_.erase(opIdentifierURL);
   }
   END_LOCK_MUTEX
}
      

Association::Association(const std::string& sessionType,
                         const std::string& assocType,
                         const std::string& assocHandle,
                         const std::string& macKey,
                         const boost::posix_time::ptime& expiresAt)
{
   // errors should NEVER occur here becaues the underlying cryto library
   // won't ever fail to do a simple base64 decode. still, check and 
   // log any errors so we are made aware of them
   std::vector<unsigned char> macKeyBytes;
   Error error = core::system::crypto::base64Decode(macKey, &macKeyBytes);
   if (error)
      LOG_ERROR(error);
   
   assign(sessionType, assocType, assocHandle, macKey, macKeyBytes, expiresAt);
}
  
   
namespace {   
   
// predicate for endpointURL/assocHandle match
bool associationMatches(
             const http::URL& endpointURL,
             const std::string& assocHandle,
             const AssociationCache::AssociationEntry& associationEntry)
{
   return associationEntry.first == endpointURL &&
          associationEntry.second.assocHandle() == assocHandle;
}
   
// predicate for checking expired status
bool associationExpired(
               const AssociationCache::AssociationEntry& associationEntry)
{
   return associationEntry.second.expired();
}
   
}
   
AssociationCache& associationCache()
{
   static AssociationCache instance;
   return instance;
}
   
        
bool AssociationCache::lookup(
                     const http::URL& endpointURL,
                     const boost::posix_time::time_duration& requiredFreshness,
                     Association* pAssociation)
{
   LOCK_MUTEX(mutex_)
   {
      // remove any expired entries first
      removeExpired();
      
      // scan through the entries looking for one that will remain fresh
      // at least as long as the specified freshness interval
      for (AssociationEntries::const_iterator it = associations_.begin();
           it != associations_.end();
           ++it)
      {
         if (it->first == endpointURL)
         {
            boost::posix_time::ptime expiresNotBeforeTime = 
               boost::posix_time::second_clock::universal_time() +
               requiredFreshness;
            
            if (it->second.expiresAt() > expiresNotBeforeTime)
            {
               *pAssociation = it->second ;
               return true;
            }
         }
      }
      
      // didn't find a match
      return false;
   }
   END_LOCK_MUTEX
   
   // keep compiler happy
   return false;
}
         
bool AssociationCache::lookup(const http::URL& endpointURL,
                              const std::string& assocHandle,
                              Association* pAssociation)
{
   LOCK_MUTEX(mutex_)
   {
      // remove any expired entries first
      removeExpired();
      
      // find a matching entry
      AssociationEntries::const_iterator pos = 
                                    std::find_if(
                                          associations_.begin(),
                                          associations_.end(),
                                          boost::bind(associationMatches,
                                                      endpointURL,
                                                      assocHandle,
                                                      _1));
      
      if (pos != associations_.end())
      {
         *pAssociation = pos->second;
         return true;
      }
      else
      {
         return false;
      }
   }
   END_LOCK_MUTEX

   // keep compiler happy
   return false;
}
         

void AssociationCache::add(const http::URL& endpointURL,
                           const Association& association)
{
   LOCK_MUTEX(mutex_)
   {
      // add new entries to the front so they are found by lookups prior to 
      // older entries. this presumes that associations returned from the op
      // have a constant expiration. if we find this is not the case we will
      // need a more sophisticated data structure which keys directly on the
      // expiration time.
      associations_.push_front(std::make_pair(endpointURL, association));
   }
   END_LOCK_MUTEX
}
  
void AssociationCache::remove(const http::URL& endpointURL,
                              const std::string& assocHandle)
{
   LOCK_MUTEX(mutex_)
   {
      associations_.remove_if(boost::bind(associationMatches,
                                          endpointURL,
                                          assocHandle,
                                          _1));
   }
   END_LOCK_MUTEX
}

 
void AssociationCache::removeExpired()
{
   associations_.remove_if(associationExpired);
}
   
void extractKeyValueMessage(const std::string& message, http::Fields* pFields)
{
   // Spec for Key-Value form:  openid 2.0: 4.1.1. Key-Value Form Encoding
   
   // iterate over the lines
   using namespace boost ;
   char_separator<char> lineSeparator("\n");
   tokenizer<char_separator<char> > lines(message, lineSeparator) ;
   for (tokenizer<char_separator<char> >::iterator 
        lineIter = lines.begin(); 
        lineIter != lines.end();
        ++lineIter)
   {
      // get line (skip empty lines)
      std::string line(*lineIter);
      algorithm::trim(line);
      if (line.empty())
         continue;
      
      // extract name and value
      std::string name ;
      std::string value ;
      
      // find : delimiter
      size_t colonLoc = line.find(':');
      if (colonLoc != 0 &&
          colonLoc != std::string::npos)
      {
         // extract name
         name = line.substr(0, colonLoc);
         algorithm::trim(name);
         
         // continue on to value if we got a name
         if (!name.empty())
         {
            size_t valueLoc = colonLoc + 1;
            if (line.length() > valueLoc)
            {
               value = line.substr(valueLoc);
               algorithm::trim(value);
            }
            
            // add the field
            pFields->push_back(std::make_pair(name,value));
         }
      }
   }
}

} // namespace open_id
} // namespace google_auth
} // namespace addins
} // namespace server


