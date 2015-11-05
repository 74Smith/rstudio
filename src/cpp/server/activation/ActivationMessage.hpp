/*
 * ActivationMessage.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef ACTIVATION_MESSAGE_HPP
#define ACTIVATION_MESSAGE_HPP

#include <string>
#include <vector>

#include <boost/function.hpp>

#include <core/Error.hpp>

#include <core/system/Crypto.hpp>

namespace rstudio {
namespace activation {

inline core::Error sig(const std::string& m, std::string* pSig)
{
   unsigned char k[] = {34,56,89,146,22,98,47,230,4,8,98,162,7,33,201};
   std::vector<unsigned char> kv(k, k + 15);

   std::vector<unsigned char> s;
   core::Error error = core::system::crypto::HMAC_SHA2(m, kv, &s);
   if (error)
      return error;

   return core::system::crypto::base64Encode(&s[0], s.size(), pSig);
}

} // namespace activation
} // namespace rstudio

#endif // ACTIVATION_MESSAGE_HPP

