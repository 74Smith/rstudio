/*
 * LauncherOptions.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef LAUNCHER_OPTIONS_HPP
#define LAUNCHER_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>

#include <core/FilePath.hpp>

namespace rstudio {
namespace core {
   class ProgramStatus;
}
}

namespace rstudio {
namespace launcher {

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

   bool pamSessionsClose() const
   {
      return pamSessionsClose_;
   }

   std::string monitorSharedSecret() const
   {
      return std::string(monitorSharedSecret_.c_str());
   }

   std::string sharedSecret() const
   {
      return std::string(sharedSecret_.c_str());
   }

   core::FilePath rVersionsPath() const
   {
      return rVersionsPath_;
   }

   std::string sharedStoragePath() const
   {
      return sharedStoragePath_;
   }

   bool projectSharingEnabled() const
   {
      return projectSharingEnabled_;
   }

private:
   std::string serverUser_;
   std::string pamProfile_;
   bool pamSessionsClose_;
   std::string monitorSharedSecret_;
   std::string sharedSecret_;
   core::FilePath rVersionsPath_;
   std::string sharedStoragePath_;
   bool projectSharingEnabled_;
};

} // namespace launcher
} // namespace rstudio

#endif // LAUNCHER_OPTIONS_HPP

