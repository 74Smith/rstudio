/*
 * ActivationVerifyConfig.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "ActivationVerifyConfig.hpp"

#include <core/Error.hpp>
#include <core/FilePath.hpp>

using namespace core;

namespace activation {

VerifyConfig& verifyConfig()
{
   static VerifyConfig instance;
   return instance;
}

VerifyConfig::VerifyConfig()
{
   Error error = settings_.initialize(
                              FilePath("/var/lib/rstudio-server/verify"));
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
