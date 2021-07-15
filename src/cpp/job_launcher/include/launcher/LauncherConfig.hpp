/*
 * LauncherConfig.hpp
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

#ifndef LAUNCHER_CONFIG_HPP
#define LAUNCHER_CONFIG_HPP

#include <set>
#include <string>

#include <boost/shared_ptr.hpp>

#include <launcher/Cluster.hpp>

namespace rstudio {
namespace core {
   class Error;
   class FilePath;
}
}

namespace rstudio {
namespace job_launcher {

class Config : boost::noncopyable
{
private:
   // impl
   class impl;
   boost::shared_ptr<impl> pImpl_;

   // loads the actual input from whatever source
   // and formats it into a list of lines
   virtual core::Error load(std::vector<std::string>* pLines) = 0;

public:
   Config();
   virtual ~Config() {}

   // reads/parses the loaded configuration and ensures the config is well-formed
   core::Error read();

   // performs additional strong validation on the configuration
   // this guarantees things like file paths exist, are writeable, etc
   // this goes beyond the simple
   core::Error validate();

   const std::string& address() const;
   const std::string& port() const;
   bool enableSsl() const;
   const std::string& certFile() const;
   const std::string& certKeyFile() const;
   const std::string& serverUser() const;
   const std::string& adminGroup() const;
   bool authEnabled() const;
   int threadPoolSize() const;
   unsigned int requestTimeoutSeconds() const;
   unsigned int bootstrapTimeoutSeconds() const;
   unsigned int heartbeatIntervalSeconds() const;
   unsigned int jobExpiryHours() const;
   uint32_t maxMessageSize() const;
   bool enableDebugLogging() const;
   bool unprivilegedMode() const;
   core::FilePath scratchPath() const;
   core::FilePath loggingDir() const;
   core::FilePath secureCookieKeyFile() const;
   const std::vector<boost::shared_ptr<Cluster> >& clusters() const;

   virtual std::string configSource() const = 0;
};

class FileConfig : public Config
{
public:
   FileConfig(const std::string& file) : file_(file) {}
   virtual std::string configSource() const { return file_; }

private:
   virtual core::Error load(std::vector<std::string>* pLines);

   std::string file_;
};

class MemoryConfig : public Config
{
public:
   MemoryConfig(const std::string& configStr) : config_(configStr) {}
   virtual std::string configSource() const { return std::string(); }

private:
   virtual core::Error load(std::vector<std::string>* pLines);

   std::string config_;
};

// config initialization - used to set which configuration type is used
// call this before accessing config singleton
core::Error useFileConfig(const std::string& file);
core::Error useMemoryConfig(const std::string& configStr);

// singleton file-based config
// if no use config methods (above) are called, will use the default file config
Config& config();

} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_CONFIG_HPP

