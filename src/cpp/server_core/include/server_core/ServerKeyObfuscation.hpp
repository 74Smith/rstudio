/*
 * ServerKeyObfuscation.hpp
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef SERVER_CORE_SERVER_KEY_OBFUSCATION_HPP
#define SERVER_CORE_SERVER_KEY_OBFUSCATION_HPP

// this macro obfuscate the encryption key used for the postgres password, 
// with the goal of making it difficult to decrypt the password even if
// the customer leaks their own (secure cookie) key. The "magic numbers"
// here are used by other Pro products with the same purpose
#define OBFUSCATE_KEY(key) \
std::vector<unsigned char> obscure{223, 99, 111, 160, 122, 212, 223, 105, 37, 190}; \
for (std::size_t i = 0; i < key.size(); ++i) { key[i] ^= obscure[i % obscure.size()]; }

#endif /* SERVER_CORE_SERVER_KEY_OBFUSCATION_HPP */
