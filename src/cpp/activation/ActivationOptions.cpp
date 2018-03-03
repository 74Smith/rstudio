/*
 * ActivationOptions.cpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

#include "ActivationOptions.hpp"

#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>


using namespace rstudio::core;

namespace rstudio {
namespace activation {

Options& options()
{
   static Options instance;
   return instance;
}

std::istream& operator>>(std::istream& in, OutputFormat& format)
{
   std::string token;
   in >> token;
   if (token == "text")
      format = OutputFormat::TEXT;
   else if (token == "json")
      format = OutputFormat::JSON;
   else
      format = OutputFormat::AUTO;
   return in;
}

ProgramStatus Options::read(int argc, char * const argv[])
{
   using namespace boost::program_options ;

   // define options
   program_options::OptionsDescription optionsDesc("rserver-activation");

   options_description activation("activation");
   activation.add_options()
      ("quiet",
       bool_switch(&quiet_)->default_value(false),
       "don't print status messages")
      ("proxy",
       value<std::string>(&proxy_)->default_value(""),
       "proxy server for internet requests")
      ("command",
       value<std::string>(&command_),
       "licensing command")
      ("argument",
       value<std::string>(&argument_)->default_value(""),
       "licensing command argument")
      ("userspace",
       bool_switch(&userspace_)->default_value(false),
       "license non-elevated")
      ("output",
       value<OutputFormat>(&outputFormat_)->default_value(OutputFormat::AUTO, "auto"),
       "output format: auto (default), text, or json")
      ("lease-token",
       value<std::string>(&leaseToken_)->default_value(""),
       "name of event to signal lease release");
   optionsDesc.commandLine.add(activation);
   optionsDesc.positionalOptions.add("command", 1);
   optionsDesc.positionalOptions.add("argument", 1);

   // read options
   ProgramStatus status = core::program_options::read(optionsDesc, argc, argv);
   if (status.exit())
      return status;

   // return status
   return ProgramStatus::run();
}

} // namespace activation
} // namespace rstudio
