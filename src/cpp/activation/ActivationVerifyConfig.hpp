/*
 * ActivationVerifyConfig.hpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
 *
 */

#ifndef ACTIVATION_VERIFY_CONFIG_HPP
#define ACTIVATION_VERIFY_CONFIG_HPP

#include <boost/noncopyable.hpp>

#include <core/Settings.hpp>
#include <core/Error.hpp>

namespace rstudio {
namespace activation {

// singleton
class VerifyConfig ;
VerifyConfig& verifyConfig();

class VerifyConfig : boost::noncopyable
{
public:
   VerifyConfig() : userspace_(false) {}

   // userspace true == admin elevation not needed, settings written to
   // user directory; must call init before other calls
   core::Error init(bool userspace);

   void update(const std::string& proxy, bool offline);

   std::string proxy() const;
   bool offline() const;
   bool userspace() const;

private:
   bool userspace_;
   core::Settings settings_;
};

} // namespace activation
} // namespace rstudio

#endif // ACTIVATION_VERIFY_CONFIG_HPP

