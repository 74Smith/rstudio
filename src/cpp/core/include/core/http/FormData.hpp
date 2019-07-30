/*
 * FormData.hpp
 *
 * Copyright (C) 2019 by RStudio, Inc.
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

#ifndef CORE_HTTP_FORM_DATA_HPP
#define CORE_HTTP_FORM_DATA_HPP

#include <boost/function.hpp>

#include <core/http/Header.hpp>

namespace rstudio {
namespace core {
namespace http {

struct FormData
{
   Headers headers;
   std::string data;
   std::string rawData;
   bool complete;

   FormData() :
      complete(true)
   {
   }

   FormData(const std::string& rawData) :
      rawData(rawData),
      complete(true)
   {
   }

   FormData(const Headers& headers,
            const std::string& data,
            const std::string& rawData,
            bool complete) :
      headers(headers),
      data(data),
      rawData(rawData),
      complete(complete)
   {
   }
};

typedef boost::function<bool(const FormData&, bool)> FormHandler;

} // namespace http
} // namespace core
} // namespace rstudio

#endif // CORE_HTTP_FORM_DATA_HPP
