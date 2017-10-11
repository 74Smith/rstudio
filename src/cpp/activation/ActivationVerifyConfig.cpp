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

FilePath getVerifyConfigPath()
{
   FilePath verifyConfigPath(LICENSE_MANAGER_VERIFY_CONFIG);
   if (!FilePath::isRootPath(LICENSE_MANAGER_VERIFY_CONFIG))
   {
      FilePath userHomePath = core::system::userHomePath("R_USER|HOME");
      verifyConfigPath = core::system::userSettingsPath(
            userHomePath,
            LICENSE_MANAGER_USER_APP_CONFIG).complete(LICENSE_MANAGER_VERIFY_CONFIG);
   }
   return verifyConfigPath;
}

} // anonymous namespace

VerifyConfig& verifyConfig()
{
   static VerifyConfig instance;
   return instance;
}

VerifyConfig::VerifyConfig()
{
   Error error = settings_.initialize(getVerifyConfigPath());
   if (error)
      LOG_ERROR(error);
}

void VerifyConfig::update(const std::string& proxy, bool offline)
{
   settings_.beginUpdate();
   settings_.set("proxy", proxy);
   settings_.set("offline", offline);
   settings_.endUpdate();
}

void VerifyConfig::setElevate(bool elevate)
{
   settings_.beginUpdate();
   settings_.set("elevate", elevate);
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

bool VerifyConfig::elevate() const
{
   return settings_.getBool("elevate", true);
}

} // namespace activation
} // namespace rstudio
