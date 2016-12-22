/*
 * ActivationMain.cpp
 *
 * Copyright (C) 2009-16 by RStudio, Inc.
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

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/FilePath.hpp>

#include <core/system/System.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/Process.hpp>
#include <core/system/ShellUtils.hpp>
#include <core/ProgramStatus.hpp>

#include "ActivationOptions.hpp"
#include "ActivationContextLocal.hpp"
#include "ActivationVerifyConfig.hpp"

#include "limelm-config.h"

using namespace rstudio;
using namespace rstudio::core;
using namespace rstudio::activation;

namespace {

bool verifyArgumentProvided(const std::string& name)
{
   if (activation::options().argument().empty())
   {
      std::cerr << "'" << name << "' argument required for "
                << activation::options().command() << " command"
                << std::endl;
      return false;
   }
   else
   {
      return true;
   }
}

void updateVerifyConfig(bool offline)
{
   // only do this when we have root (since it requires writing to
   // /etc/rstudio/verify)
   using namespace activation;
   if (core::system::effectiveUserIsRoot())
   {
      if (offline)
         verifyConfig().update("", true);
      else
         verifyConfig().update(options().proxy(), false);
   }
}

} // anonymous namespace

int main(int argc, char * const argv[]) 
{
   try
   {       
      // initialize log based on executable name
      FilePath exePath;
      Error error = core::system::executablePath(argv[0], &exePath);
      if (error)
      {
         std::cerr << error << std::endl;
         return EXIT_FAILURE;
      }
      initializeSystemLog(exePath.stem(), core::system::kLogLevelWarning);

      // ignore SIGPIPE
      error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // read program options
      activation::Options& options = activation::options();
      core::ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode() ;

      // create the activation context
      ActivationContextLocal ctx;

      // validate that we got a handle to the 
      if (!ctx.loadData(exePath.parent()))
      {
         std::cerr << "Could not obtain product handle" << std::endl;
         return EXIT_FAILURE;
      }

      // set proxy if requested
      if (!options.proxy().empty())
         ctx.setProxy(options.proxy());

      // verify command can be executed without priv
      if (options.command() == "verify")
      {
         return ctx.verify();
      }

      // other commands require priv unless we are in user-only mode
      // (they don't technically require priv, however we enforce this
      // so that end users on the server can't call activation functions)
      if (!core::system::effectiveUserIsRoot())
      {
         std::cerr << "root privilege is required to execute the "
                   << options.command() << " command" << std::endl;
         return EXIT_FAILURE;
      }

      // ...on with dispatching commands

      if (options.command() == "initialize")
      {
         return ctx.initialize();
      }
      else if (options.command() == "status")
      {
         return ctx.status();
      }
      else if (options.command() == "status-offline")
      {
         return ctx.status();
      }
      else if (options.command() == "extend-evaluation" ||
               options.command() == "extend-evaluation-offline")
      {
         // determine offline status
         bool offline = options.command() == "extend-evaluation-offline";

         if (verifyArgumentProvided("key"))
         {
            int status = ctx.extendEvaluation(options.argument(), offline);

            // update verify config for eval extension
            if (status == EXIT_SUCCESS)
               updateVerifyConfig(offline);

            return status;
         }
         else
         {
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "activate")
      {
         if (verifyArgumentProvided("key"))
         {
            int status = ctx.activate(options.argument());

            // update verify config for successful online activation
            if (status == EXIT_SUCCESS)
               updateVerifyConfig(false);

            return status;
         }
         else
         {
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "activate-offline-request")
      {
         if (verifyArgumentProvided("key"))
            return ctx.activateOfflineRequest(options.argument());
         else
            return EXIT_FAILURE;
      }
      else if (options.command() == "activate-offline")
      {
         if (verifyArgumentProvided("file"))
         {
            int status = ctx.activateOffline(options.argument());

            // update verify config for successful offline activation
            if (status == EXIT_SUCCESS)
               updateVerifyConfig(true);

            return status;
         }
         else
         {
            return EXIT_FAILURE;
         }
      }
      else if (options.command() == "deactivate")
      {
         int status = ctx.deactivate();

         // update verify config for successful online deactivation
         if (status == EXIT_SUCCESS)
            updateVerifyConfig(false);

         return status;
      }
      else if (options.command() == "deactivate-offline")
      {
         int status = ctx.deactivateOffline();

         // update verify config for successful offline deactivation
         if (status == EXIT_SUCCESS)
            updateVerifyConfig(true);

         return status;
      }
      else
      {
         std::cerr
               << "Unrecognized command '" << options.command() << "' ("
               << "valid commands are initialize, status, "
               << "activate, deactivate, extend-evaluation, status-offline, "
               << "activate-offline-request, activate-offline, "
               << "deactivate-offline, and extend-evaluation-offline)"
               << std::endl;
         return EXIT_FAILURE;
      }
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE ;
}

