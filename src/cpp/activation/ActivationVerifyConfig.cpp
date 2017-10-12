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

namespace {

FilePath getVerifyConfigPath(bool userspace)
{
   if (!userspace)
   {
      return FilePath(LICENSE_MANAGER_VERIFY_CONFIG);
   }
   else
   {
      return core::system::userSettingsPath(
         core::system::userHomePath("R_USER|HOME"),
         LICENSE_MANAGER_USER_VERIFY_CONFIG).complete("verify");
   }
}

} // anonymous namespace

VerifyConfig& verifyConfig()
{
   static VerifyConfig instance;
   return instance;
}

core::Error VerifyConfig::init(bool userspace)
{
   Error error = settings_.initialize(getVerifyConfigPath(userspace));
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }
   userspace_ = userspace;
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

} // namespace activation
} // namespace rstudio
