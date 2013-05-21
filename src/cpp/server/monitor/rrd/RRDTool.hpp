/*
 * RRDTool.hpp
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

#ifndef SERVER_ADMIN_RRDTOOL_HPP
#define SERVER_ADMIN_RRDTOOL_HPP

#include <string>
#include <queue>
#include <vector>

#include <boost/utility.hpp>

#include <core/system/Process.hpp>
#include <core/DateTime.hpp>

namespace core {
   class Error;
}

namespace server {
namespace admin {
namespace rrd {

struct CommandResponse;

struct Command
{
   Command(const std::string& name,
           const std::vector<std::string>& args,
           boost::function<void(const CommandResponse&)> onResponse)
      : name(name), args(args), onResponse(onResponse)
   {
   }

   std::string name;
   std::vector<std::string> args;
   boost::function<void(const CommandResponse&)> onResponse;
};

struct CommandResponse
{
   Command command;
   boost::posix_time::time_duration duration;
   std::string error;
};


class RRDTool : boost::noncopyable
{
public:
   // initialize the rrdtool service
   core::Error initialize();

   // submit a command to rrdtool
   void submitCommand(const Command& command);

   // poll to submit commands and process responses
   void poll();

private:
   bool onContinue(core::system::ProcessOperations& process);
   void onStdout(core::system::ProcessOperations& process,
                 const std::string& output);
   void onStderr(core::system::ProcessOperations& process,
                 const std::string& output);
   void onExit(int exitStatus);

private:
   std::queue<Command> commandQueue_;
   std::queue<Command> runningCommandQueue_;
   core::system::ProcessSupervisor processSupervisor_;
};


} // namespace rrd
} // namespace admin
} // namespace server

#endif // SERVER_ADMIN_RRDTOOL_HPP

