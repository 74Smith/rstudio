/*
 * PAMSessionOptions.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef PAM_SESSION_OPTIONS_HPP
#define PAM_SESSION_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>

namespace rstudio {
namespace core {
   class ProgramStatus;
}
}

namespace rstudio {
namespace pam_session {

// singleton
class Options ;
Options& options();   
   
class Options : boost::noncopyable
{
private:
   Options() {}
   friend Options& options();
   // COPYING: boost::noncopyable
   
public:
   core::ProgramStatus read(int argc, char * const argv[]);

   std::string serverUser() const
   {
      return std::string(serverUser_.c_str());
   }

   std::string pamProfile() const
   {
      return std::string(pamProfile_.c_str());
   }
   
private:
   std::string serverUser_;
   std::string pamProfile_;
};

} // namespace pam_session
} // namespace rstudio

#endif // PAM_SESSION_OPTIONS_HPP

