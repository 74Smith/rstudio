/*
 * Jupyter.cpp
 *
 * Copyright (C) 2019 by RStudio, Inc.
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

#include <server/jupyter/Jupyter.hpp>

#include <boost/algorithm/string.hpp>

#include <core/Error.hpp>

using namespace rstudio::core ;

namespace rstudio {
namespace server {
namespace jupyter {

namespace {

core::system::Options s_labOptions;
core::system::Options s_notebookOptions;

core::system::Options parseOptionsFromString(const std::string& optionsStr)
{
   core::system::Options options;

   // split options by spaces
   std::vector<std::string> args;
   boost::split(args, optionsStr, boost::is_any_of(" "));

   // each option itself is further split by an equals sign
   // if there is no equals, then the option only has a key (and no value)
   for (const std::string& arg : args)
   {
      size_t pos = arg.find('=');
      if (pos == std::string::npos)
         options.emplace_back(arg, std::string());
      else
         options.emplace_back(arg.substr(0, pos), arg.substr(pos+1));
   }

   return options;
}

void parseLabOptions()
{
   std::string args = jupyter::options().labCommand() + " " + jupyter::options().labArgs();
   s_labOptions = parseOptionsFromString(args);
}

void parseNotebookOptions()
{
   std::string args = jupyter::options().notebookCommand() + " " + jupyter::options().notebookArgs();
   s_notebookOptions = parseOptionsFromString(args);
}

} // anonymous namespace

core::system::Options labOptions()
{
   return s_labOptions;
}

core::system::Options notebookOptions()
{
   return s_notebookOptions;
}

Error initialize()
{
   ProgramStatus status = jupyter::options().read();
   if (status.exit())
      return systemError(boost::system::errc::protocol_error, ERROR_LOCATION);

   parseLabOptions();
   parseNotebookOptions();

   return Success();
}

} // namespace jupyter
} // namespace server
} // namespace rstudio
