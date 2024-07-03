#include "JitAdapter.hpp"

#include <boost/lexical_cast.hpp>

#include <core/Log.hpp>

namespace rstudio {
namespace server {
namespace user_service {

OpenIdAdapter::OpenIdAdapter(const OpenIdAdapterOptions& options) :
   options_(options)
{
}

void OpenIdAdapter::adaptUser(const std::string& userName,
               core::json::Object& claims,
               ScimUser& user) const
{
   const auto emailClaim = options_.emailClaim;
   if (!emailClaim.empty())
   {
      if (claims.hasMember(emailClaim) && claims[emailClaim].isString())
      {
         user.email = claims[emailClaim].getString();
      }
   }

   const auto nameClaim = options_.nameClaim;
   if (!nameClaim.empty())
   {
      if (claims.hasMember(nameClaim) && claims[nameClaim].isString())
      {
         user.displayName = claims[nameClaim].getString();
      }
   }

   const auto userIdClaim = options_.posixIdClaim;
   if (!userIdClaim.empty())
   {
      if (claims.hasMember(userIdClaim) && claims[userIdClaim].isString())
      {
         try {
            user.userId = boost::lexical_cast<u_int32_t>(claims[userIdClaim].getString());
         } catch (const boost::bad_lexical_cast&) {
            LOG_WARNING_MESSAGE("Failed to convert user id claim to uint32_t: " + claims[userIdClaim].getString());
         }
      }
   }

   const auto posixName = options_.posixNameClaim;
   if (!posixName.empty())
   {
      if (claims.hasMember(posixName) && claims[posixName].isString())
      {
         user.posixName = claims[posixName].getString();
      }
   }

   const auto homeDirClaim = options_.homeDirectoryClaim;
   if (!homeDirClaim.empty())
   {
      if (claims.hasMember(homeDirClaim) && claims[homeDirClaim].isString())
      {
         user.homeDirectory = claims[homeDirClaim].getString();
      }
   }
}

} // namespace user_service
} // namespace server
} // namespace rstudio
