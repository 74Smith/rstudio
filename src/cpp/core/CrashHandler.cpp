/*
 * CrashHandler.cpp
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

#include <core/CrashHandler.hpp>

#include <sstream>

#include <core/Settings.hpp>
#include <core/StringUtils.hpp>
#include <core/system/System.hpp>
#include <core/system/Environment.hpp>

#include "config.h"

#ifndef RSTUDIO_CRASHPAD_ENABLED
namespace rstudio {
namespace core {
namespace crash_handler {

Error initialize()
{
   return Success();
}

} // namespace crash_handler
} // namespace core
} // namespace rstudio
#else

#include <crashpad/client/crashpad_client.h>
#include <crashpad/client/crash_report_database.h>
#include <crashpad/client/settings.h>

#define kCrashHandlingEnabled         "crash-handling-enabled"
#define kCrashHandlingEnabledDefault  true
#define kCrashDatabasePath            "crash-db-path"
#define kCrashDatabasePathDefault     ""
#define kUploadUrl                    "upload-url"
#define kUploadUrlDefault             "https://sentry.io/api/ide/minidump/?sentry_key=<key>"
#define kUploadDumps                  "uploads-enabled"
#define kUploadDumpsDefault           true

#define kCrashHandlerEnvVar           "RS_CRASH_HANDLER_PATH"

namespace rstudio {
namespace core {
namespace crash_handler {

namespace {

boost::shared_ptr<crashpad::CrashpadClient> s_crashpadClient;

Error readOptions(Settings* pSettings)
{
#ifdef RSTUDIO_SERVER
   FilePath optionsFile("/etc/rstudio/crash-handler.conf");
#else
   #ifdef _WIN32
      FilePath optionsFile = core::system::systemSettingsPath("RStudio", false).complete("crash-handler.conf");
   #else
      FilePath optionsFile = FilePath("/etc/rstudio/crash-handler.conf");
   #endif

   if (!optionsFile.exists())
   {
      // admin-level file does not exist - check for existence of user file
      optionsFile = core::system::userSettingsPath(core::system::userHomePath(),
                                                   "R",
                                                   false).complete("crash-handler.conf");
   }
#endif

   if (optionsFile.exists())
   {
      Error error = pSettings->initialize(optionsFile);
      if (error)
         LOG_ERROR(error);
   }

   return Success();
}

base::FilePath googleFilePath(const std::string& str)
{
#ifdef _WIN32
   std::string utf8Str = core::string_utils::systemToUtf8(str);
   std::wstring wideStr = core::string_utils::utf8ToWide(utf8Str);
   return base::FilePath(wideStr);
#else
   return base::FilePath(str);
#endif
}

void logClientCreation(const base::FilePath& handlerPath,
                       const base::FilePath& databasePath,
                       const std::string& uploadUrl)
{
#ifdef _WIN32
   std::wstringstream msg;
   std::wstring uploadUrlStr = core::string_utils::utf8ToWide(uploadUrl);
#else
   std::sstringstream msg;
   const std::string& uploadUrlStr = uploadUrl;
#endif

    msg << "Initializing crashpad client:" <<
           " handlerPath=" << handlerPath.value() <<
           " databasePath=" << databasePath.value() <<
           " uploadUrl=" << uploadUrlStr;

#ifdef _WIN32
    std::string message = core::string_utils::wideToUtf8(msg.str());
#else
    std::string message = msg.str();
#endif

    LOG_INFO_MESSAGE(message);
}

} // anonymous namespace

Error initialize()
{
#ifndef RSTUDIO_CRASHPAD_ENABLED
   return Success();
#endif

   Settings settings;
   Error error = readOptions(&settings);
   if (error)
      return error;

   // if crash handling is explicitly disabled, exit out
   bool crashHandlingEnabled = settings.getBool(kCrashHandlingEnabled, kCrashHandlingEnabledDefault);
   if (!crashHandlingEnabled)
      return Success();

   // get the path to the crashpad database
   std::string databasePathStr = settings.get(kCrashDatabasePath, kCrashDatabasePathDefault);
   if (databasePathStr.empty())
   {
#ifdef RSTUDIO_SERVER
      // server mode - default database path to default tmp location
      FilePath tmpPath;
      error = FilePath::tempFilePath(&tmpPath);
      if (error)
         return error;
      databasePathStr = tmpPath.parent().childPath("crashpad_database").absolutePath();
#else
      // desktop mode - default database path to user settings path
      databasePathStr = core::system::userSettingsPath(core::system::userHomePath(),
                                                       "R",
                                                       true).childPath("crashpad_database").absolutePath();
#endif
   }
   base::FilePath databasePath = googleFilePath(databasePathStr);

   // determine if dumps should be uploaded automatically
   std::string uploadUrl = settings.get(kUploadUrl, kUploadUrlDefault);
   bool uploadDumps = settings.getBool(kUploadDumps, kUploadDumpsDefault) && !uploadUrl.empty();

   // get the path to the crashpad handler
   FilePath exePath;
   error = core::system::executablePath(nullptr, &exePath);
   if (error)
      return error;

   // get the path for the crash handler - this may be overridden via env var
   // for supporting development setups
   base::FilePath handlerPath;
   std::string crashHandlerPathEnv = core::system::getenv(kCrashHandlerEnvVar);
   if (!crashHandlerPathEnv.empty())
   {
      handlerPath = googleFilePath(crashHandlerPathEnv);
   }
   else
   {
      #ifndef _WIN32
         // for server, we use the crash handler proxy to ensure that the crashpad handler
         // is run with the correct permissions (otherwise ptrace will not work if setuid is used)
         #ifdef RSTUDIO_SERVER
            handlerPath = googleFilePath(exePath.parent().childPath("crash-handler-proxy").absolutePath());
         #else
            handlerPath = googleFilePath(exePath.parent().childPath("crashpad_handler").absolutePath());
         #endif
      #else
         handlerPath = googleFilePath(exePath.parent().childPath("crashpad_handler.com").absolutePath());
#endif
   }

   // open the crashpad database
   std::unique_ptr<crashpad::CrashReportDatabase> pDatabase =
         crashpad::CrashReportDatabase::Initialize(databasePath);
   if (pDatabase != nullptr && pDatabase->GetSettings() != nullptr)
      pDatabase->GetSettings()->SetUploadsEnabled(uploadDumps);
   else
      return systemError(boost::system::errc::no_such_file_or_directory, ERROR_LOCATION);

   logClientCreation(handlerPath, databasePath, uploadUrl);

   // initialize and start crashpad client
   s_crashpadClient.reset(new crashpad::CrashpadClient());
   std::map<std::string, std::string> annotations;
   std::vector<std::string> args;

#ifdef __linux__
   bool success = s_crashpadClient->StartHandlerAtCrash(handlerPath,
                                                        databasePath,
                                                        base::FilePath(),
                                                        uploadUrl,
                                                        annotations,
                                                        args);
#else
   bool success = s_crashpadClient->StartHandler(handlerPath,
                                                 databasePath,
                                                 base::FilePath(),
                                                 uploadUrl,
                                                 annotations,
                                                 args,
                                                 true,
                                                 false);

#endif

   return success ? Success() : systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
}

} // namespace crash_handler
} // namespace core
} // namespace rstudio

#endif
