#include <core/http/Cookie.hpp>
#include <core/http/SecureCookie.hpp>
#include <core/http/Request.hpp>
#include <core/SafeConvert.hpp>
#include <core/system/PosixSystem.hpp>

using namespace rstudio::core;
using namespace system;

int main(int argc, char** argv)
{
   if (argc < 2)
      return exitFailure("No user-id specified", ERROR_LOCATION);

   Error error = http::secure_cookie::initialize();
   if (error)
      return exitFailure(error, ERROR_LOCATION);

   std::string userId = argv[1];
   int expireHours = (argc > 2) ? (safe_convert::stringTo(argv[2], 1)) : 24;

   http::Cookie authCookie =
         http::secure_cookie::createSecureCookie("user-id", userId, http::Request(),
                                                  boost::posix_time::time_duration(expireHours, 0, 0, 0),
                                                  "/", false);

   std::cout << authCookie.cookieHeaderValue() << std::endl;
}
