/*
 * Options.hpp
 *
 * Copyright (C) 2021 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef LAUNCHER_IMPLS_LOCAL_OPTIONS_HPP
#define LAUNCHER_IMPLS_LOCAL_OPTIONS_HPP

#include <impls/OptionsBase.hpp>

#include <boost/date_time.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

// singleton
class Options;
Options& options();
   
class Options : public OptionsBase
{
private:
   Options();
   friend Options& options();
   // COPYING: boost::noncopyable
   
public:
   virtual ~Options() {}

   std::string rsandboxPath() const { return rsandboxPath_; }
   bool saveUnspecifiedOutput() const { return saveUnspecifiedOutput_; }
   bool unprivilegedMode() const { return unprivilegedMode_ || unprivileged_; }
   core::FilePath secureCookieKeyFile() const { return core::FilePath(secureCookieKeyFile_); }
   boost::posix_time::time_duration nodeConnectionTimeout() const;
   bool verifySslCerts() const { return verifySslCerts_; }
   boost::posix_time::time_duration streamIdleTimeout() const;

protected:
   core::ProgramStatus readImpl(
      int argc,
      char * const argv[],
      const std::string& configFile,
      std::ostream& osWarnings,
      boost::program_options::options_description& program) override;

private:
   std::string rsandboxPath_;
   bool saveUnspecifiedOutput_;
   bool unprivileged_;
   bool unprivilegedMode_;
   std::string secureCookieKeyFile_;
   int nodeConnectionTimeoutSeconds_;
   bool verifySslCerts_;
   int streamIdleTimeoutSeconds_;
};

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_LOCAL_OPTIONS_HPP


