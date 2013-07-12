/*
 * TableDataSource.hpp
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

#ifndef SERVER_ADMIN_UTILS_TABLE_DATA_SOURCE_HPP
#define SERVER_ADMIN_UTILS_TABLE_DATA_SOURCE_HPP

#include <string>
#include <vector>
#include <iostream>

#include <boost/foreach.hpp>
#include <boost/format.hpp>
#include <boost/bind.hpp>
#include <boost/function.hpp>
#include <boost/date_time/c_local_time_adjustor.hpp>

#include <core/Algorithm.hpp>
#include <core/DateTime.hpp>
#include <core/SafeConvert.hpp>
#include <core/StringUtils.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/json/Json.hpp>

#define kColumnAlignCenter "column-align-center"

namespace admin {
namespace utils {

template<typename T>
class TableDataSource : boost::noncopyable
{
public:

   struct Column
   {
      typedef boost::function<bool(const T&,const T&)> Comparator;

      explicit Column(const std::string& name = std::string(),
                      const std::string& classNames = std::string(),
                      const Comparator& comparator = Comparator(),
                      bool defaultDescending = true)
         : name(name),
           classNames(classNames),
           comparator(comparator),
           defaultDescending(defaultDescending)
      {
      }
      std::string name;
      std::string classNames;
      Comparator comparator;
      bool defaultDescending;
   };

   struct SortSpec
   {
      explicit SortSpec(int column = -1, bool descending = true)
         : column(column), descending(descending)
      {
      }

      bool empty() const { return column == -1; }

      int column;
      bool descending;
   };

protected:  
   TableDataSource(const std::string& name,
                   const std::string& caption,
                   int displayLength,
                   bool showBorder,
                   bool condensed,
                   const std::vector<Column>& columns,
                   const SortSpec& defaultSort = SortSpec(),
                   const std::string& sDom =
                        "<'row-fluid'<'span4'l><'span3'r><'span5'f>>t"
                        "<'row-fluid'<'span6'i><'span6'p>>" )
      : name_(name),
        caption_(caption),
        displayLength_(displayLength),
        showBorder_(showBorder),
        condensed_(condensed),
        columns_(columns),
        defaultSort_(defaultSort),
        sDom_(sDom)
   {
   }

public:

   std::string tableHTML() const
   {
      // build columns dynamically (also note whether sorting is supported)
      std::ostringstream ostrColumns;
      core::json::Array colsJson;
      BOOST_FOREACH(const Column& column, columns_)
      {
         ostrColumns << "<th";
         if (!column.classNames.empty())
            ostrColumns << " class='" << column.classNames << "'";
         ostrColumns << ">"
                     << core::string_utils::htmlEscape(column.name)
                     << "</td>";

         core::json::Object colJson;
         if (!column.classNames.empty())
            colJson["sClass"] = column.classNames;
         else
            colJson["sClass"] = core::json::Value();
         colJson["bSortable"] = !column.comparator.empty();
         if (column.defaultDescending)
         {
            core::json::Array sortingJson;
            sortingJson.push_back("desc");
            sortingJson.push_back("asc");
            colJson["asSorting"] = sortingJson;
         }
         colsJson.push_back(colJson);
      }
      std::ostringstream ostrColsJson;
      core::json::write(colsJson, ostrColsJson);

      boost::format fmt(
         "<div class='page-header'>\n"
         "<span class='lead'>%1%</span>\n"
         "<a class='btn btn-small pull-right' title='Refresh data'\n"
         "   onclick=\"dt = $('.%2%-data-table').dataTable();\n"
                      "dt.fnClearTable(true); return false;\">\n"
         "     <i class='icon-refresh admin-button-icon'></i>\n"
         "</a>\n"
         "</div>\n"
         "<table class='%2%-data-table table table-striped %7% %8%'>\n"
         "<thead>\n"
         "    %3%\n"
         "</thead>\n"
         "<tbody>\n"
         "</tbody>\n"
         "</table>\n"

         "<script>\n"
         "$(document).ready(function() {\n"
         "   $('.%2%-data-table').dataTable({\n"
         "      'aaSorting': [],\n"
         "      'bProcessing': true,\n"
         "      'iDisplayLength': %4%,\n"
         "      'aLengthMenu': [10, 25, 50, 100, 250, 500],\n"
         "      'bStateSave': true,\n"
         "      'iCookieDuration': 60*60*24*7,  // 1 week (in seconds)\n"
         "      'fnStateSaveParams': function (oSettings, oData) {\n"
         "          oData.iStart = 0;\n"
         "          oData.oSearch.sSearch = '';\n"
         "      },\n"
         "      'fnPreDrawCallback': function( oSettings ) {\n"
         "          window.scrollTo(0, 0);\n"
         "      },\n"
         "      'aoColumns': %5%,\n"
         "      'bServerSide': true,\n"
         "      'bDeferRender': true,\n"
         "      'sAjaxSource': '%2%-data-source',\n"
         "      'sDom': \"%6%\",\n"
         "      'oLanguage': {\n"
         "         'sLengthMenu': '_MENU_ per page',\n"
         "         'sProcessing': 'Loading data...',\n"
         "         'sZeroRecords': '(None)'\n"
         "      }\n"
         "  });\n"
         "  $('.%2%-data-table').dataTable().fnSetFilteringDelay();"
         "} );\n"      
         "</script>\n"
      );

      return boost::str(fmt % caption_
                            % name_
                            % ostrColumns.str()
                            % displayLength_
                            % ostrColsJson.str()
                            % sDom_
                            % (showBorder_ ? "table-bordered" : "")
                            % (condensed_ ? "table-condensed" : ""));
   }


   void handleRequest(const core::http::Request& request,
                      const std::vector<T>& data,
                      core::http::Response* pResponse) const
   {
      // read parameters
      int sEcho = request.queryParamValue<int>("sEcho", 0);
      size_t iDisplayStart = request.queryParamValue<size_t>("iDisplayStart",
                                                             0);
      size_t iDisplayLength = request.queryParamValue<size_t>("iDisplayLength",
                                                              0);
      std::string sSearch = request.queryParamValue("sSearch");

      // check for sort spec
      bool hasSortSpec = false;
      size_t iSortCol = 0;
      bool descending = true;
      core::http::Fields::const_iterator it =
            core::http::util::findField(request.queryParams(), "iSortCol_0");
      if (it != request.queryParams().end())
      {
         hasSortSpec = true;
         iSortCol = core::safe_convert::stringTo<size_t>(it->second, 0);
         descending = request.queryParamValue("sSortDir_0") == "desc";
      }
      else if (!defaultSort_.empty())
      {
         hasSortSpec = true;
         iSortCol = defaultSort_.column;
         descending = defaultSort_.descending;
      }

      // filter the entries on search term if need be
      const std::vector<T>* pTargetEntries = &data;
      std::vector<T> filteredEntries;
      if (!sSearch.empty())
      {
         core::algorithm::copy_if(data.begin(),
                                  data.end(),
                                  std::back_inserter(filteredEntries),
                                  boost::bind(&TableDataSource::includeRow,
                                              this, _1, sSearch));
         pTargetEntries = &filteredEntries;
      }

      // sort if necessary
      std::vector<T> sortedData;
      if (hasSortSpec && (iSortCol >= 0) && (iSortCol < columns_.size()) &&
          !columns_[iSortCol].comparator.empty())
      {
         // make a copy
         sortedData = *pTargetEntries;

         // determine comparator
         typename Column::Comparator comparator = columns_[iSortCol].comparator;
         if (descending)
            comparator = boost::bind(comparator, _2, _1);

         // do the sort
         std::sort(sortedData.begin(), sortedData.end(), comparator);

         // point to the sorted data
         pTargetEntries = &sortedData;
      }

      // cap boundaries
      iDisplayStart = std::min(iDisplayStart, pTargetEntries->size()-1);
      iDisplayLength = std::min(iDisplayLength,
                                pTargetEntries->size()-iDisplayStart);

      // build data to return
      core::json::Object dataJson;
      double records = core::safe_convert::numberTo<double>(
                                                   pTargetEntries->size(), 0);
      dataJson["iTotalRecords"] = records;
      dataJson["iTotalDisplayRecords"] = records;
      dataJson["sEcho"] = sEcho;
      core::json::Array rowsJson;
      for (size_t i=iDisplayStart; i<(iDisplayStart+iDisplayLength); i++)
      {
         core::json::Object rowJson = rowAsJson(pTargetEntries->at(i));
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

protected:

   static std::string formatUserLink(const std::string& username)
   {
      boost::format fmt("<a target='_self' href='users?%1%'>%1%</a>");
      return boost::str(fmt % core::string_utils::htmlEscape(username, true));
   }

   static std::string formatString(const std::string& value)
   {
      return core::string_utils::htmlEscape(value);
   }

   template<typename N>
   static std::string formatNumber(N value)
   {
      return core::safe_convert::numberToString(value);
   }

   static std::string formatPercent(double value)
   {
      boost::format fmt("%1.1f");
      return boost::str(fmt % value);
   }

   static std::string formatMB(double value)
   {
      int mb = static_cast<int>(value / 1024 / 1024);
      boost::format fmt("%1%m");
      return boost::str(fmt % mb);
   }

   static std::string formatSeconds(double value)
   {
      return core::date_time::format(
                  core::date_time::timeFromSecondsSinceEpoch(value),
                  "%H:%M:%S");
   }

   static std::string formatDate(boost::posix_time::ptime date)
   {
      using namespace boost::posix_time;
      typedef boost::date_time::c_local_adjustor<ptime> local_adj;
      return core::date_time::format(local_adj::utc_to_local(date),
                                     "%a %b %d %I:%M %p");
   }

   static std::string formatDuration(boost::posix_time::time_duration duration)
   {
      std::ostringstream ostr;
      if (duration.hours() > 0)
      {
         // round up
         int hours = duration.hours();
         if (duration.minutes() >= 30)
              hours++;
         ostr << hours << " hr";
         if (hours > 1)
            ostr << "s";
      }
      else
      {
         ostr << std::max(duration.minutes(), 1) << " min";
         if (duration.minutes() > 1)
            ostr << "s";
      }

      return ostr.str();
   }

private:
   virtual bool includeRow(const T& row, const std::string& term) const = 0;
   virtual core::json::Object rowAsJson(const T& row) const = 0;

private:
   std::string name_;
   std::string caption_;
   int displayLength_;
   bool showBorder_;
   bool condensed_;
   std::vector<Column> columns_;
   SortSpec defaultSort_;
   std::string sDom_;
};


} // namespace utils
} // namespace admin

#endif // SERVER_ADMIN_UTILS_TABLE_DATA_SOURCE_HPP

