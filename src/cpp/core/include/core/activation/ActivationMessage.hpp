/*
 * ActivationMessage.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#ifndef CORE_ACTIVATION_MESSAGE_HPP
#define CORE_ACTIVATION_MESSAGE_HPP

#include <string>
#include <vector>
#include <gsl/gsl-lite.hpp>

#include <boost/function.hpp>

#include <shared_core/Error.hpp>

#include <core/system/Crypto.hpp>

namespace rstudio {
namespace core {
namespace activation {

inline core::Error sig(const std::string& m, std::string* pSig)
{
   unsigned char k[] = { 169, 111, 224,  24, 159, 202, 177, 179, 
                          84,  92,  68, 106,  17, 247, 163 };
   std::vector<unsigned char> kv(k, k + 15);

   std::vector<unsigned char> s;
   core::Error error = core::system::crypto::HMAC_SHA2(m, kv, &s);
   if (error)
      return error;

   return core::system::crypto::base64Encode(&s[0],
                                             gsl::narrow_cast<int>(s.size()),
                                             *pSig);
}

} // namespace activation
} // namespace core
} // namespace rstudio

#endif // CORE_ACTIVATION_MESSAGE_HPP

