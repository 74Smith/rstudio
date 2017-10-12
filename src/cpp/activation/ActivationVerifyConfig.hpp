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

   // The verify-config file can be either in a location requiring admin access to modify,
   // or in a location under the user profile. The former is typically used by server products,
   // the latter by desktop products.
   //
   // The default is to require admin access. To set for user-level access, invoke with
   // "initialize --userspace" before any other commands. This will force creation of
   // the file in userspace, and subsequent commands will find it and operate in user-space mode.
   //
   // If there is already a admin-space file, the "userspaceInit" flag will be ignored.
   core::Error init(bool userspaceInit);

   void update(const std::string& proxy, bool offline);

   std::string proxy() const;
   bool offline() const;
   bool userspace() const;

private:
   core::FilePath getVerifyConfigPath(bool userspaceInit);
   
private:
   bool userspace_;
   core::Settings settings_;
};

} // namespace activation
} // namespace rstudio

#endif // ACTIVATION_VERIFY_CONFIG_HPP

