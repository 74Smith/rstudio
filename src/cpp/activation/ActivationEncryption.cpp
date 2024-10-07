/*
 * ActivationEncryption.cpp
 *
 * Copyright (C) 2024 by RStudio, PBC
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

#include "ActivationEncryption.hpp"

#include <shared_core/Error.hpp>
#include <shared_core/system/encryption/EncryptionVersion.hpp>

namespace rstudio {
namespace activation {

core::Error activationDecrypt(const std::vector<unsigned char>& in_data, const std::vector<unsigned char>& in_key, const std::vector<unsigned char>& in_iv, std::vector<unsigned char>& out_decrypted)
{
   return core::system::crypto::v0::aesDecrypt(
       in_data,
       in_key,
       in_iv,
       out_decrypted);
}

core::Error activationEncrypt(const std::vector<unsigned char>& data, const std::vector<unsigned char>& key, const std::vector<unsigned char>& iv, std::vector<unsigned char>& out_encrypted)
{
   return core::system::crypto::v0::aesEncrypt(
       data,
       key,
       iv,
       out_encrypted);
}

} // namespace rstudio
} // namespace activation
