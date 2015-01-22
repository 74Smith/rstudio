/*
 * ActivationVerifyConfig.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef ACTIVATION_VERIFY_CONFIG_HPP
#define ACTIVATION_VERIFY_CONFIG_HPP

#include <boost/noncopyable.hpp>

#include <core/Settings.hpp>

namespace rstudio {
namespace activation {

// singleton
class VerifyConfig ;
VerifyConfig& verifyConfig();

class VerifyConfig : boost::noncopyable
{
public:
   VerifyConfig();

   void update(const std::string& proxy, bool offline);

   std::string proxy() const;
   bool offline() const;

private:
   core::Settings settings_;
};

} // namespace activation
} // namespace rstudio

#endif // ACTIVATION_VERIFY_CONFIG_HPP

