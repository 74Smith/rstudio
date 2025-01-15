/*
 * LauncherConfig.hpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <boost/noncopyable.hpp>

#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace rstudio {
namespace core {
   class Error;
} // namespace core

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

   const std::string& address() const;
   const std::string& port() const;
   bool enableSsl() const;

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

// singleton file-based config
// if no use config methods (above) are called, will use the default file config
Config& getConfig();

} // namespace job_launcher
} // namespace rstudio
