

#ifndef JIT_ADAPTER
#define JIT_ADAPTER

#include <core/json/JsonRpc.hpp>

#include "ScimUser.hpp"

namespace rstudio {
namespace server {
namespace user_service {

struct OpenIdAdapterOptions
{
   std::string emailClaim;
   std::string nameClaim;
   std::string posixIdClaim;
   std::string posixNameClaim;
   std::string homeDirectoryClaim;
};

class OpenIdAdapter
{
 public:
   OpenIdAdapter(const OpenIdAdapterOptions& options);

   void adaptUser(const std::string& userName,
                  core::json::Object& claims,
                  ScimUser& user) const;

 private:
   OpenIdAdapterOptions options_;
};

} // namespace user_service
} // namespace server
} // namespace rstudio

#endif // JIT_ADAPTER
