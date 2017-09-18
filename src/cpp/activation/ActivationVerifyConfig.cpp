/*
 * ActivationVerifyConfig.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "ActivationVerifyConfig.hpp"

#include <core/Error.hpp>
#include <core/FilePath.hpp>

#include "limelm-config.h"

using namespace rstudio::core;

namespace rstudio {
namespace activation {

VerifyConfig& verifyConfig()
{
   static VerifyConfig instance;
   return instance;
}

VerifyConfig::VerifyConfig()
{
   Error error = settings_.initialize(FilePath(LICENSE_MANAGER_VERIFY_CONFIG));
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

std::string VerifyConfig::proxy() const
{
   return settings_.get("proxy", "");
}

bool VerifyConfig::offline() const
{
   return settings_.getBool("offline", false);
}

} // namespace activation
} // namespace rstudio
