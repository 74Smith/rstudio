/*
 * ActivationMain.cpp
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

#include <iostream>

#include <boost/algorithm/string/trim.hpp>

#include <shared_core/Error.hpp>
#include <core/Log.hpp>
#include <shared_core/FilePath.hpp>

#include <core/system/System.hpp>
#include <core/system/Process.hpp>
#include <core/system/ShellUtils.hpp>
#include <core/ProgramStatus.hpp>

#include "ActivationOptions.hpp"
#include "ActivationContext.hpp"
#include "ActivationContextLocal.hpp"
#include "ActivationContextFile.hpp"
#include "ActivationContextRemote.hpp"
#include "ActivationVerifyConfig.hpp"

#include "limelm-config.h"
#include "ActivationResult.hpp"

using namespace rstudio;
using namespace rstudio::activation;

namespace {

void fillCommands(const char** in, std::vector<std::string> *pOut)
{
   for (unsigned i = 0; in[i] != nullptr; i++)
   {
      pOut->push_back(in[i]);
   }
}

std::string supportedCommands()
{
   std::string supported;

   // fill supported list of commands
   std::vector<std::string> commands;
   fillCommands(ActivationContextLocal::s_supportedCommands, &commands);
   fillCommands(ActivationContextRemote::s_supportedCommands, &commands);
   std::sort(commands.begin(), commands.end());

   // output each command
   for (unsigned i = 0; i < commands.size(); i++)
   {
      supported.append(commands[i]);
      if (i < commands.size() - 1)
         supported.append(", ");
      if (i == commands.size() - 2)
         supported.append("and ");
   }
   return supported;
}

} // anonymous namespace

int main(int argc, char * const argv[])
{
   // if no arguments, print version/usage
   if (argc == 1)
   {
      std::cout << "RStudio License Manager " PACKAGE_VERSION << std::endl
                << std::endl
                << "Supported commands: " << supportedCommands() << std::endl;
      return EXIT_SUCCESS;
   }
   try
   {
      // initialize log based on executable name
      core::FilePath exePath;
      core::Error error = core::system::executablePath(argv[0], &exePath);
      if (error)
      {
         result().reportFailed("exe path", core::activation::LicError::FAIL, error);
         return EXIT_FAILURE;
      }
      core::system::initializeSystemLog(exePath.getStem(), core::log::LogLevel::WARN, false);

      // ignore SIGPIPE
      error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         result().reportError("SigPipe", core::activation::LicError::FAIL, error);

      // read program options
      activation::Options& options = activation::options();
      core::ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode() ;

      // "get-verify" is an informational command to obtain location of verify-config file,
      // if any, and whether it is userspace location or machine location.
      // Used by desktop program to determine if licensing has been initialized and if
      // elevation will be needed. Does not need elevation. Always outputs JSON.
      if (options.command() == "get-verify")
      {
         verifyConfig().reportVerifyPath();
         return EXIT_SUCCESS;
      }

      error = verifyConfig().init(options.command() == "initialize",
                                  options.userspace());
      if (error)
      {
         result().reportFailed("verify init", core::activation::LicError::FAIL, error);
         return EXIT_FAILURE;
      }

      // The --userspace command-line switch is only a suggestion, and not a reliable way
      // to know if we're in userspace mode. Now that we know, set it to match the actual
      // value in case someone tries to use it down the road.
      options.setUserspace(verifyConfig().userspace());

      // most commands require priv unless we are in user-only mode
      // (most don't technically require priv, however we enforce this so that
      // end users on the server can't call activation functions)
      if (options.command() != "verify" &&
          options.command() != "acquire-lease" &&
          options.command() != "acquire-lease-verbose" &&
#ifdef LICENSE_MANAGER_DESKTOP_BUILD
          // more permissive command usage on desktop builds; enables per-system licensing as
          // administrator but use by non-administrators
          options.command() != "status-offline" &&
          options.command() != "status-remote" &&
#endif
          !effectiveUserHasSufficientPriv())
      {
         std::stringstream msg;
         msg << "root privilege is required to execute the "
             << options.command() << " command";
         result().reportFailed(options.command(), core::activation::LicError::PERMISSION, msg.str());
         return EXIT_FAILURE;
      }

      // the LimeLM activation context to work with
      boost::shared_ptr<ActivationContext> pctx;

      // the status command is special; we want status on both local and
      // remote licensing systems
      if (options.command() == "status")
      {
         // the status command is only for interactive use, and does not support
         // outputting to JSON
         options.setOutputFormat(OutputFormat::TEXT);

         // report license server version
         std::cout << "RStudio License Manager " PACKAGE_VERSION << std::endl << std::endl;

         // report file status
         ActivationContextFile fileCtx;
         if (fileCtx.loadData(exePath.getParent()))
         {
            std::cout << "-- License file status --" << std::endl;
            fileCtx.dispatchCommand(options.command(), options.argument());
         }

         // report local license status
         pctx = boost::shared_ptr<ActivationContext>(
               new ActivationContextLocal());
         std::cout << "-- Local license status --" << std::endl;
         if (pctx->loadData(exePath.getParent()))
         {
            pctx->dispatchCommand(options.command(), options.argument());
         }

         // check to see if we're also configured to connect to a licensing
         // server
         std::cout << "-- Floating license status --" << std::endl << std::endl;
         pctx = boost::shared_ptr<ActivationContext>(
               new ActivationContextRemote());

         if (pctx->loadData(exePath.getParent()) &&
             boost::static_pointer_cast<ActivationContextRemote>
               (pctx)->hasSavedServer())
         {
            pctx->dispatchCommand(options.command(), options.argument());
         }
         else
         {
            std::cout << "License server not in use." << std::endl;
         }
         return EXIT_SUCCESS;
      }
      else if (options.command() == "deactivate")
      {
         // the deactivate command has special behavior when used with a
         // registered licensed server
         pctx = boost::shared_ptr<ActivationContext>(
               new ActivationContextRemote());

         if (pctx->loadData(exePath.getParent()) &&
             boost::static_pointer_cast<ActivationContextRemote>
               (pctx)->hasSavedServer())
         {
            return pctx->dispatchCommand(options.command(), options.argument());
         }

         // and with a license file
         pctx = boost::shared_ptr<ActivationContext>(new ActivationContextFile());
         if (pctx->loadData(exePath.getParent()))
         {
            return pctx->dispatchCommand(options.command(), options.argument());
         }

         // reset to release the remote activation context, triggering a
         // local activation context to be created below
         pctx.reset();
      }
      else if (options.command() == "verify" ||
               options.command() == "acquire-lease" ||
               options.command() == "acquire-lease-verbose" ||
               options.command() == "activate-file" ||
               options.command() == "status-offline" ||
               options.command() == "status-remote" ||
               options.command() == "activate")
      {
         // these commands have special behavior if a license file is present
         pctx = boost::shared_ptr<ActivationContext>(new ActivationContextFile());
         bool hasFile = pctx->loadData(exePath.getParent());
         if (options.command() == "activate-file")
         {
            // this command doesn't require a license file
            return pctx->dispatchCommand(options.command(), options.argument());
         }
         else if (hasFile)
         {
            // we loaded a license file, so use it to invoke the command
            return pctx->dispatchCommand(options.command(), options.argument());
         }
         // reset to release the file activation context
         pctx.reset();
      }

      if (!pctx)
      {
         // create the activation context corresponding to this command, if we
         // haven't already
         pctx = ActivationContext::createContext(options.command());
      }

      if (!pctx)
      {
         // if we were unable to determine the activation context based on
         // the command, then it isn't a command we recognize.
         std::stringstream msg;
         msg << "Unrecognized command '" << options.command() << "'."
             << std::endl << std::endl
             << "Valid commands are: " << supportedCommands();
         result().reportFailed("license command", core::activation::LicError::FAIL, msg.str());
         return EXIT_FAILURE;
      }

      // load the licensing data into the activation context
      if (!pctx->loadData(exePath.getParent()))
      {
         std::stringstream msg;
         msg  << "Failed to load licensing data from " << exePath.getParent();
         result().reportFailed("loading license data", core::activation::LicError::PDETS, msg.str());
         return EXIT_FAILURE;
      }

      // set proxy if requested
      if (!options.proxy().empty())
         pctx->setProxy(options.proxy());

      // tell the activation context to process the command
      return pctx->dispatchCommand(options.command(), options.argument());
   }
   CATCH_UNEXPECTED_EXCEPTION

   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

#ifdef _WIN32
int WINAPI WinMain(HINSTANCE hInstance,
                   HINSTANCE hPrevInstance,
                   LPSTR lpCmdLine,
                   int nShowCmd)
{
   return main(__argc, __argv);
}
#endif
