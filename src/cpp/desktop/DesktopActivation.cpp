/*
 * DesktopActivation.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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

#include "DesktopActivation.hpp"
#include <core/activation/Activation.hpp>

#include <boost/format.hpp>
#include <boost/bind.hpp>

#include <core/Error.hpp>
#include <core/Thread.hpp>
#include <core/DateTime.hpp>
#include <core/PeriodicCommand.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/json/JsonRpc.hpp>

#include <core/system/ShellUtils.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace desktop {
namespace activation {

namespace {

const int kWarningWindowDays = 15;
const int kGracePeriodDays = 30;

// TODO (gary) provide a way to change this for troubleshooting purposes?
// TODO (gary) what's a reasonable default?
const int kServerLicenseRetrySeconds = 30;

#define kServerLicenseType                   "server-license-type"
#define kServerLicenseRetrySeconds           "license-retry-seconds"
#define kLicenseTypeLocal                    "local"
#define kLicenseTypeRemote                   "remote"
#define kMissingLicenseManager               "Missing required product component"

} // anonymous namespace

DesktopActivation::DesktopActivation(const core::FilePath& licenseManagerPath) :
      licenseManagerPath_(licenseManagerPath),
      pLicenseManagerProcess_(NULL),
      initialized_(false)
   {}

bool DesktopActivation::allowProductUsage()
{
   return core::activation::allowProductUsage(kGracePeriodDays);
}

std::string DesktopActivation::activationStateMessage()
{
   return core::activation::currentLicenseStateMessage(kGracePeriodDays, kWarningWindowDays);
}

Error DesktopActivation::initialize()
{
   if (initialized_)
   {
      LOG_ERROR_MESSAGE("Duplicate call to initialize");
      core::activation::setLicenseExpired();
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
   }
   initialized_ = true;

   // if the license manager doesn't exist then we are unlicensed
   if (!licenseManagerPath_.exists())
   {
      core::activation::setLicenseExpired();
      LOG_ERROR_MESSAGE(kMissingLicenseManager);
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
   }

   // TODO (gary) read license type from... somewhere
#if 0
   std::string licenseType(options().getOverlayOption(kServerLicenseType));
   if (licenseType.empty() || licenseType == kLicenseTypeLocal)
   {
      // update license state
      updateLicenseState(licenseManagerPath_);

      // schedule periodic additional updates
      scheduler::addCommand(boost::shared_ptr<ScheduledCommand>(
         new PeriodicCommand(boost::posix_time::hours(12),
                             boost::bind(updateLicenseState),
                             false)));
   }
   else if (licenseType == kLicenseTypeRemote)
   {
#endif
      // acquire our initial lease on the floating license
      acquireLicense();
#if 0
   }
   else
   {
      core::activation::setLicenseExpired();
      LOG_ERROR_MESSAGE("Unrecognized license type '" + licenseType + "'; "
            "product license cannot not be loaded.");
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
   }
#endif
   return Success();
}

void DesktopActivation::acquireLicense()
{
   // Floating license server keeps running once started. We supply a function to
   // perform the startup.
   core::activation::acquireLicense(
      licenseManagerPath_,
      kServerLicenseRetrySeconds,
      boost::bind(&DesktopActivation::runLicenseManager, this, _1, _2, _3, _4));
}

// adapter from Qt Process Handling to core::activation::RunProgramFunction
core::Error DesktopActivation::runLicenseManager(
      const std::string& exe,
      const std::vector<std::string>& args,
      const core::system::ProcessOptions& options,
      const core::system::ProcessCallbacks& cb)
{
   if (pLicenseManagerProcess_)
   {
      core::activation::setLicenseExpired();
      LOG_ERROR_MESSAGE("Trying to start duplicate activation utility");
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
   }
   pLicenseManagerProcess_ = new QProcess();
   pLicenseManagerProcess_->setProcessChannelMode(QProcess::SeparateChannels);
   // TODO (gary) flesh this out
   // pLicenseManagerProcess_->start(QString::fromUtf8(exe.c_str()), argList);
   // connect slots for exit, output ready to read
   connect(pLicenseManagerProcess_,
                         SIGNAL(finished(int,QProcess::ExitStatus)),
                         this, SLOT(onLicenseManagerExited(int,QProcess::ExitStatus)));
   return Success();
}

bool DesktopActivation::updateLicenseState()
{
   return core::activation::updateLicenseState(licenseManagerPath_);
}

void DesktopActivation::onLicenseManagerExited(int exitCode, QProcess::ExitStatus exitStatus)
{

}

} // namespace activation
} // namespace desktop
} // namespace rstudio
