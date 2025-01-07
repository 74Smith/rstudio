/*
 * CodeServerProduct.hpp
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

#ifndef SERVER_CODE_SERVER_PRODUCT_HPP
#define SERVER_CODE_SERVER_PRODUCT_HPP

#include <string>

namespace rstudio {
namespace server {
namespace code_server {

enum Product
{
   VSCode,
   Positron,

   UNKNOWN
};

const std::string productName(Product product);
const std::string productPrefix(Product product);
const Product productFromString(const std::string& productString);

} // namespace code_server
} // namespace server
} // namespace rstudio

#endif // SERVER_CODE_SERVER_PRODUCT_HPP