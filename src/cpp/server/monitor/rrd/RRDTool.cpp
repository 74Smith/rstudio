/*
 * RRDTool.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include "RRDTool.hpp"

#include <boost/bind.hpp>
#include <boost/algorithm/string/join.hpp>

#include <core/Error.hpp>
#include <core/Log.hpp>

using namespace core;

namespace server {
namespace admin {
namespace rrd {
  
namespace {



} // anonymous namespace
   

Error RRDTool::initialize()
{
   // use default options
   core::system::ProcessOptions options;

   // tell it to wait for std input
   std::vector<std::string> args;
   args.push_back("-");

   // register callbacks
   core::system::ProcessCallbacks cb;
   cb.onContinue = boost::bind(&RRDTool::onContinue, this, _1);



   return Success();
}


void RRDTool::submitCommand(const Command& command)
{
   commandQueue_.push(command);
}


void RRDTool::poll()
{
   processSupervisor_.poll();
}

bool RRDTool::onContinue(core::system::ProcessOperations& process)
{
   while(!commandQueue_.empty())
   {
      // get the command
      Command command = commandQueue_.front();
      commandQueue_.pop();

      // send it to rrd
      std::ostringstream ostr;
      ostr << command.name << " "
           << boost::algorithm::join(command.args, " ")
           << std::endl;
      process.writeToStdin(ostr.str(), false);

      // register it as a running command
      runningCommandQueue_.push(command);
   }


   return true;
}

void RRDTool::onStdout(core::system::ProcessOperations& process,
                       const std::string& output)
{
   std::cerr << output << std::endl;
}

void RRDTool::onStderr(core::system::ProcessOperations& process,
                       const std::string& output)
{

}

void RRDTool::onExit(int exitStatus)
{

}



} // namespace rrd
} // namespace admin
} // namespace server

