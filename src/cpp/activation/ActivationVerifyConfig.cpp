/*
 * ActivationVerifyConfig.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
 *
 */

#include "ActivationVerifyConfig.hpp"

#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/system/System.hpp>

#include "limelm-config.h"

using namespace rstudio::core;

namespace rstudio {
namespace activation {

VerifyConfig& verifyConfig()
{
   static VerifyConfig instance;
   return instance;
}

core::Error VerifyConfig::init(bool userspaceInit)
{
   Error error = settings_.initialize(getVerifyConfigPath(userspaceInit));
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }
   
   if (userspaceInit && userspace_)
   {
      // intialized into userspace mode; write it so existence of config file triggers
      // userspace mode for all subsequent commands
      settings_.set("userspace", true);
   }
   return Success();
}

void VerifyConfig::update(const std::string& proxy, bool offline)
{
   settings_.beginUpdate();
   settings_.set("proxy", proxy);
   settings_.set("offline", offline);
   settings_.endUpdate();
}

std::string VerifyConfig::proxy() const
{
   return settings_.get("proxy", "");
}

bool VerifyConfig::offline() const
{
   return settings_.getBool("offline", false);
}

bool VerifyConfig::userspace() const
{
   return userspace_;
}

FilePath VerifyConfig::getVerifyConfigPath(bool userspaceInit)
{
   // existing admin-space config file always wins
   FilePath adminConfig = FilePath(LICENSE_MANAGER_VERIFY_CONFIG);
   if (adminConfig.exists())
   {
      return adminConfig;
   }
   
   FilePath userConfig = core::system::userSettingsPath(
                                         core::system::userHomePath("R_USER|HOME"),
                                         LICENSE_MANAGER_USER_VERIFY_CONFIG).complete("verify");
   if (userConfig.exists() || userspaceInit)
   {
      // either already have a user-mode file, or requested it be created
      userspace_ = true;
      return userConfig;
   }
   
   // default to admin mode
   return adminConfig;
}
   
} // namespace activation
} // namespace rstudio
