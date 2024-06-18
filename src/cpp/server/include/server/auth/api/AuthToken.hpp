#ifndef SERVER_AUTH_TOKEN
#define SERVER_AUTH_TOKEN

namespace rstudio {
namespace server {
namespace auth {
namespace api {

/**
 * @brief The permission of a token
 * A token with a READ permission will be able to
 * make http requests with the following methods:
 * GET, HEAD, OPTIONS
 * 
 * A token with a WRITE permission has the same permissions
 * as a token with a READ permission, but can also make
 * http requests with the following methods:
 * POST, PUT, PATCH
 * 
*/
enum class Permission
{
   READ,
   WRITE
};

/**
 * @brief The access level of a token
 * A token with a USER access level will be able to
 * access all user information except for the user's
 * shadow password.
 * 
 * A token with an ADMIN access level will be able to
 * access all user information including the user's
 * shadow password.
*/
enum class AccessLevel
{
   USER,
   ADMIN
};

/* 
 * The database stores different types of tokens for different purposes.
 */
enum class ApiTokenType
{
   USER_SERVICE = 0,    // Access user service API from SSO providers + internal nss service tokens identified by name
   SUPER_ADMIN_API = 1, // Ability to impersonate users
   ADMIN_API = 2,       // Perform admin functions, read-only (chronicle)
   USER_API = 3         // Perform api calls with normal user privs
};

inline std::string getNameFromTokenType(ApiTokenType type)
{
   switch (type)
   {
      case ApiTokenType::USER_SERVICE:
          return "user-service";
      case ApiTokenType::USER_API:
          return "user";
      case ApiTokenType::ADMIN_API:
          return "admin";
      case ApiTokenType::SUPER_ADMIN_API:
          return "super-admin";
   }
   return std::string();
}

inline bool getTokenTypeFromName(const std::string& type, ApiTokenType* pResult)
{
   
   if (type.empty() || type == "user-service")
      *pResult = ApiTokenType::USER_SERVICE;
   else if (type == "user")
      *pResult = ApiTokenType::USER_API;
   else if (type == "admin")
      *pResult = ApiTokenType::ADMIN_API;
   else if (type == "super-admin")
      *pResult = ApiTokenType::SUPER_ADMIN_API;
   else
      return false;
   return true;
}

/**
 * @brief A struct representing the scope of a token
 * 
*/
struct Scope
{
   Permission permission;
   AccessLevel accessLevel;
};

/**
 * @brief A struct representing a token
 * 
 * This struct represents a token in the token store.
*/
struct Token
{
   std::string key;
   std::string identity;
   std::string name;
   std::string filePath;
   boost::posix_time::ptime expiry;
   boost::posix_time::ptime lastUsed;
   boost::posix_time::ptime created;
   Scope scope;
   bool isHashed;
   bool isEphemeral;
   ApiTokenType apiTokenType;
   std::string username;       // Optional: user associated with this token for mgmt UI and/or api access
};

} // namespace token
} // namespace auth
} // namespace server
} // namespace rstudio

#endif // SERVER_AUTH_TOKEN
