/*
 * AdminDataTable.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#ifndef SERVER_ADMIN_DATA_TABLE_HPP
#define SERVER_ADMIN_DATA_TABLE_HPP

#include <string>
#include <vector>
#include <iostream>

#include <boost/foreach.hpp>
#include <boost/format.hpp>
#include <boost/bind/bind.hpp>
#include <boost/function.hpp>

#include <core/Algorithm.hpp>
#include <core/DateTime.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/StringUtils.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/Util.hpp>

#include <shared_core/json/Json.hpp>

#include <server_core/http/HeaderConstants.hpp>

#define kColAlignCenter "column-align-center"

using namespace boost::placeholders;

namespace rstudio {
namespace admin {

template<typename T>
class DataTable : boost::noncopyable
{
public:
   virtual ~DataTable() {}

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
   DataTable(const std::string& name,
             const std::string& caption,
             int displayLength,
             bool showBorder,
             bool condensed,
             const std::vector<Column>& columns,
             const SortSpec& defaultSort = SortSpec(),
             bool includeHeader = true,
             int autoRefreshMs = 60000,
             const std::string& sDom =
                  "<'row-fluid'<'span4'l><'span3'r><'span5'f>>"
                  "<'row-fluid'<'span12't>>"
                  "<'row-fluid'<'span6'i><'span6'p>>" )
      : name_(name),
        caption_(caption),
        displayLength_(displayLength),
        showBorder_(showBorder),
        condensed_(condensed),
        columns_(columns),
        defaultSort_(defaultSort),
        includeHeader_(includeHeader),
        autoRefreshMs_(autoRefreshMs),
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
            sortingJson.push_back(core::json::Value("desc"));
            sortingJson.push_back(core::json::Value("asc"));
            colJson["asSorting"] = sortingJson;
         }
         colsJson.push_back(colJson);
      }
      std::ostringstream ostrColsJson;
      colsJson.write(ostrColsJson);

      std::string fmtStr;
      if (includeHeader_)
      {
         fmtStr +=
            "<div class='page-header'>\n"
            "<span class='lead'>%1%</span>\n"
            "<a class='btn btn-small pull-right' title='Refresh data'\n"
            "   onclick=\"dt = $('.%2%-data-table').dataTable();\n"
                         "dt.fnClearTable(true); return false;\">\n"
            "     <i class='icon-refresh admin-button-icon'></i>\n"
            "</a>\n"
            "</div>\n";
      }
      fmtStr +=
         "<table class='%2%-data-table table table-striped %7% %8%'>\n"
         "<thead>\n"
         "    %3%\n"
         "</thead>\n"
         "<tbody>\n"
         "</tbody>\n"
         "</table>\n"

         "<script>\n"
         "$(document).ready(function() {\n"
         "   $('.%2%-data-table').on('draw.dt', function() { if (typeof onDataTableDraw !== 'undefined') { onDataTableDraw(); } }).dataTable({\n"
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
         "      'sAjaxSource': '%2%-data-source%9%',\n"
         "      'sDom': \"%6%\",\n"
         "      'oLanguage': {\n"
         "         'sLengthMenu': '_MENU_ per page',\n"
         "         'sProcessing': 'Loading data...',\n"
         "         'sZeroRecords': '(None)'\n"
         "      }\n"
         "  });\n"
         "  $('.%2%-data-table').dataTable().fnSetFilteringDelay();\n"
         "  if (%10% > 0) {\n"
         "     setInterval(function() {\n"
         "        $('.%2%-data-table').dataTable().fnStandingRedraw();\n"
         "     }, %10%);\n"
         "  }\n"
         "} );\n"
         "</script>\n";
      ;
      boost::format fmt(fmtStr);

      return boost::str(fmt % caption_
                            % name_
                            % ostrColumns.str()
                            % displayLength_
                            % ostrColsJson.str()
                            % sDom_
                            % (showBorder_ ? "table-bordered" : "")
                            % (condensed_ ? "table-condensed" : "")
                            % dataSourceQueryString()
                            % autoRefreshMs_);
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
                                  boost::bind(&DataTable::includeRow,
                                              this, _1, sSearch));
         pTargetEntries = &filteredEntries;
      }

      // sort if necessary
      std::vector<T> sortedData;
      if (hasSortSpec && (iSortCol < columns_.size()) &&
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
         if (!rowJson.isEmpty())
            rowsJson.push_back(rowJson);
      }
      dataJson["aaData"] = rowsJson;
      std::stringstream str;
      dataJson.write(str);

      // set response
      pResponse->setNoCacheHeaders();
      pResponse->setContentType("application/json");
      pResponse->setBody(str);

      // do not refresh credentials since tables are updated automatically
      pResponse->addHeader(kRStudioRpcRefreshAuthCreds, "0");
   }

private:
   virtual bool includeRow(const T& row, const std::string& term) const = 0;
   virtual core::json::Object rowAsJson(const T& row) const = 0;
   virtual std::string dataSourceQueryString() const { return std::string(); }

private:
   std::string name_;
   std::string caption_;
   int displayLength_;
   bool showBorder_;
   bool condensed_;
   std::vector<Column> columns_;
   SortSpec defaultSort_;
   bool includeHeader_;
   int autoRefreshMs_;
   std::string sDom_;
};

} // namespace admin
} // namespace rstudio

#endif // SERVER_ADMIN_DATA_TABLE_HPP

