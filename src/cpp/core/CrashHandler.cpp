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
#include <core/system/PosixSystem.hpp>

#include <crashpad/client/crashpad_client.h>
#include <crashpad/client/crash_report_database.h>
#include <crashpad/client/settings.h>

namespace rstudio {
namespace core {
namespace crash_handler {

namespace {

boost::shared_ptr<crashpad::CrashpadClient> s_crashpadClient;

} // anonymous namespace

Error initialize()
{
#ifndef RSTUDIO_CRASHPAD_ENABLED
   return Success();
#endif

   FilePath exePath;
   Error error = core::system::executablePath(nullptr, &exePath);
   if (error)
      return error;
   base::FilePath handlerPath(exePath.parent().childPath("crash-handler-proxy").absolutePath());

   base::FilePath tmpDir("/tmp/crashpad_database");

   std::unique_ptr<crashpad::CrashReportDatabase> pDatabase = crashpad::CrashReportDatabase::Initialize(tmpDir);
   if (pDatabase != nullptr && pDatabase->GetSettings() != nullptr)
   {
      pDatabase->GetSettings()->SetUploadsEnabled(false);
   }

   s_crashpadClient.reset(new crashpad::CrashpadClient());
   bool success = s_crashpadClient->StartHandlerAtCrash(handlerPath,
                                                        tmpDir,
                                                        base::FilePath(),
                                                        "",
                                                        std::map<std::string, std::string>(),
                                                        std::vector<std::string>());

   return success ? Success() : systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
}

} // namespace crash_handler
} // namespace core
} // namespace rstudio



