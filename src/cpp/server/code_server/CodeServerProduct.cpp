/*
 * CodeServerProduct.cpp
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

#include <server/code_server/CodeServerProduct.hpp>

namespace rstudio {
namespace server {
namespace code_server {

const std::string productName(Product product)
{
   switch (product)
   {
   case Product::VSCode:
      return "VS Code";
   case Product::Positron:
      return "Positron";
   default:
      return "Unknown";
   }
}

const std::string productPrefix(Product product)
{
   switch (product)
   {
   case Product::VSCode:
      return "vscode";
   case Product::Positron:
      return "positron";
   default:
      return "unknown";
   }
}

const Product productFromString(const std::string& productString)
{
   if (productString == "vscode")
      return Product::VSCode;
   else if (productString == "positron")
      return Product::Positron;
   else
      return Product::UNKNOWN;
}

} // namespace code_server
} // namespace server
} // namespace rstudio
