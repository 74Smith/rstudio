#include "JitAdapter.hpp"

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
      if (claims.hasMember(userIdClaim) && claims[userIdClaim].isInt())
      {
         user.userId = claims[userIdClaim].getInt();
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
