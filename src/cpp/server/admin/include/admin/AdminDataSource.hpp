/*
 * AdminDataSource.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#ifndef SERVER_ADMIN_DATA_SOURCE_HPP
#define SERVER_ADMIN_DATA_SOURCE_HPP

#include <string>
#include <vector>
#include <iostream>

#include <boost/bind.hpp>
#include <boost/function.hpp>

#include <core/Algorithm.hpp>
#include <core/SafeConvert.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/json/Json.hpp>

namespace admin {
namespace data_source {

template<typename T>
void handleDataSourceRequest(
         const core::http::Request& request,
         const std::vector<T>& data,
         boost::function<bool(const T&, const std::string&)> filterFunction,
         boost::function<core::json::Object(const T&)> renderFunction,
         core::http::Response* pResponse)
{
   // read parameters
   int sEcho = request.queryParamValue<int>("sEcho", 0);
   size_t iDisplayStart = request.queryParamValue<size_t>("iDisplayStart", 0);
   size_t iDisplayLength = request.queryParamValue<size_t>("iDisplayLength", 0);
   std::string sSearch = request.queryParamValue("sSearch");

   // filter the entries on search term if need be
   const std::vector<T>* pTargetEntries = &data;
   std::vector<T> filteredEntries;
   if (!sSearch.empty())
   {
      core::algorithm::copy_if(data.begin(),
                               data.end(),
                               std::back_inserter(filteredEntries),
                               boost::bind(filterFunction, _1, sSearch));
      pTargetEntries = &filteredEntries;
   }

   // cap boundaries
   iDisplayStart = std::min(iDisplayStart, pTargetEntries->size()-1);
   iDisplayLength = std::min(iDisplayLength,
                             pTargetEntries->size()-iDisplayStart);

   // build data to return
   core::json::Object dataJson;
   double records = core::safe_convert::numberTo<double>(pTargetEntries->size(), 0);
   dataJson["iTotalRecords"] = records;
   dataJson["iTotalDisplayRecords"] = records;
   dataJson["sEcho"] = sEcho;
   core::json::Array rowsJson;
   for (size_t i=iDisplayStart; i<(iDisplayStart+iDisplayLength); i++)
   {
      core::json::Object rowJson = renderFunction(pTargetEntries->at(i));
      if (!rowJson.empty())
         rowsJson.push_back(rowJson);
   }
   dataJson["aaData"] = rowsJson;
   std::stringstream str;
   core::json::write(dataJson, str);

   // set response
   pResponse->setNoCacheHeaders();
   pResponse->setContentType("application/json");
   pResponse->setBody(str);
}

} // namesapce data_source
} // namespace admin

#endif // SERVER_ADMIN_DATA_SOURCE_HPP

