
#ifndef USER_SERVICE_SCIM_USER_HPP
#define USER_SERVICE_SCIM_USER_HPP

namespace rstudio {
namespace server {
namespace user_service {

struct ScimUser
{
   std::string id{""};
   std::string version{""};
   std::string userName{""};
   std::string email{""};
   std::string givenName{""};
   std::string familyName{""};
   std::string displayName{""};
   bool active{false};
   bool admin{false};
   u_int32_t userId{0};
   std::string posixName{""};
   std::string password{""};
   std::string homeDirectory{""};
   bool locked{false};
   std::string lastSignIn{""};
   std::string created{""};
   std::string lastModified{""};
   std::vector<std::string> groups{};

   explicit operator bool()
   {
      return !id.empty();
   }

   bool operator==(const ScimUser& other) const
   {
      return id == other.id &&
             version == other.version &&
             userName == other.userName &&
             email == other.email &&
             givenName == other.givenName &&
             familyName == other.familyName &&
             displayName == other.displayName &&
             active == other.active &&
             admin == other.admin &&
             userId == other.userId &&
             posixName == other.posixName &&
             password == other.password &&
             homeDirectory == other.homeDirectory &&
             locked == other.locked;
   }
};

} // namespace user_service
} // namespace server
} // namespace rstudio

#endif
