/*
 * ActivationEncryption.hpp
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

#ifndef RSTUDIO_ACTIVATION_ENCRYPTION_HPP
#define RSTUDIO_ACTIVATION_ENCRYPTION_HPP

#include <vector>

namespace rstudio {

namespace core {
class Error;
} // namespace core

namespace activation {

/**
 * @brief Decryption for license-related encryption
 *
 * @param in_data          The license data to decrypt
 * @param in_key           The key to use for decryption
 * @param in_iv            The IV to use for decryption
 * @param out_decrypted    Output buffer for decrypted data
 *
 * @return Success on successful decryption; Error otherwise.
 */
core::Error activationDecrypt(
    const std::vector<unsigned char>& in_data,
    const std::vector<unsigned char>& in_key,
    const std::vector<unsigned char>& in_iv,
    std::vector<unsigned char>& out_decrypted);

/**
 * @brief Encryption for license-related encryption
 *
 * @param in_data          The license data to encrypt
 * @param in_key           The key to use for encryption
 * @param in_iv            The IV to use for encryption
 * @param out_encrypted    Output buffer for encrypted data
 *
 * @return Success on successful encryption; Error otherwise.
 */
core::Error activationEncrypt(
    const std::vector<unsigned char>& data,
    const std::vector<unsigned char>& key,
    const std::vector<unsigned char>& iv,
    std::vector<unsigned char>& out_encrypted);

} // namespace rstudio
} // namespace activation

#endif // RSTUDIO_ACTIVATION_ENCRYPTION_HPP
