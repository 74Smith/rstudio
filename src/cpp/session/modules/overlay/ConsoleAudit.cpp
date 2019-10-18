/*
 * ConsoleAudit.cpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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
#include <shared_core/Error.hpp>
#include <shared_core/SafeConvert.hpp>

#include <monitor/MonitorClient.hpp>

#include <session/projects/SessionProjects.hpp>
#include <session/SessionModuleContext.hpp>

using namespace rstudio::core;
using namespace rstudio::monitor::audit;

namespace rstudio {
namespace session {
namespace modules {
namespace audit {
namespace console {

namespace {

ConsoleAction consoleAction(int type, const std::string& data)
{
   using namespace projects;
   using namespace module_context;
   ConsoleAction action;
   action.sessionId = module_context::activeSession().id();
   if (projectContext().hasProject())
      action.project = createAliasedPath(projectContext().directory());
   action.pid = safe_convert::numberTo<double>(core::system::currentProcessId(),
                                               0);
   action.username = session::options().userIdentity();
   action.timestamp = date_time::millisecondsSinceEpoch();
   action.type = type;
   action.data = data;
   return action;
}

ConsoleAction s_outputBuffer;

void flushOutputBuffer()
{
   if (!s_outputBuffer.empty())
   {
      monitor::client().logConsoleAction(s_outputBuffer);
      s_outputBuffer = ConsoleAction();
   }
}

void onConsolePrompt(const std::string& prompt)
{
   flushOutputBuffer();

   ConsoleAction action = consoleAction(kConsoleActionPrompt, prompt);
   monitor::client().logConsoleAction(action);
}


void onConsoleInput(const std::string& input)
{
   ConsoleAction action = consoleAction(kConsoleActionInput, input);
   monitor::client().logConsoleAction(action);
}

void onConsoleOutput(module_context::ConsoleOutputType type,
                     const std::string& output)
{
   // determine the action type
   int actionType = (type == module_context::ConsoleOutputNormal) ?
                                kConsoleActionOutput :
                                kConsoleActionOutputError;

   // see if we can append to the existing output buffer (but never
   // buffer more than 100K)
   if (!s_outputBuffer.empty() && (actionType == s_outputBuffer.type) &&
       s_outputBuffer.data.length() < (1024 * 100))
   {
      s_outputBuffer.data += output;
   }
   // otherwise flush any existing buffer and start a new one
   else
   {
      flushOutputBuffer();
      s_outputBuffer = consoleAction(actionType, output);
   }
}

void onShutdown(bool)
{
   flushOutputBuffer();
}

} // anonymous namespace

Error initialize()
{
   using namespace module_context;
   events().onConsolePrompt.connect(onConsolePrompt);
   events().onConsoleInput.connect(onConsoleInput);
   events().onConsoleOutput.connect(onConsoleOutput);
   events().onShutdown.connect(onShutdown);

   return Success();
}

} // namespace console
} // namespace audit
} // namespace modules
} // namespace session
} // namespace rstudio
