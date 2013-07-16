/*
 * AdminUtils.cpp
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

#include <admin/AdminUtils.hpp>

#include <iostream>

#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/FileSerializer.hpp>
#include <core/http/Request.hpp>
#include <core/text/TemplateFilter.hpp>

#include <monitor/rrd/RRDGraph.hpp>

#include <admin/AdminOptions.hpp>

#include "AdminConstants.hpp"

using namespace core;

namespace admin {
namespace utils {


core::system::ProcessSupervisor& processSupervisor()
{
   static core::system::ProcessSupervisor instance;
   return instance;
}

monitor::rrd::RRDGraph& rrdGraph()
{
   using namespace monitor::rrd;
   static RRDGraph* pInstance = NULL;
   if (pInstance == NULL)
   {
      pInstance = new RRDGraph(options().rrdRrdtoolBinary(),
                               options().rrdPath().absolutePath(),
                               &processSupervisor());
   }
   return *pInstance;
}

Error renderTemplate(const std::string& name,
                     const std::map<std::string, std::string> &vars,
                     std::ostream& os)
{
   // open input stream to template
   FilePath wwwPath = admin::options().wwwPath();
   FilePath templatePath = wwwPath.childPath("templates/" + name);
   boost::shared_ptr<std::istream> pIfs;
   Error error = templatePath.open_r(&pIfs);
   if (error)
      return error;

   try
   {
      // ensure that errors are reported with exceptions (compatible
      // with behavior of boost::iostreams::copy)
      pIfs->exceptions(std::istream::failbit | std::istream::badbit);
      os.exceptions(std::istream::failbit | std::istream::badbit);

      // create a filtered stream w/ the template filter and std::ostream
      boost::iostreams::filtering_ostream filteredStream ;
      text::TemplateFilter templateFilter(vars);
      filteredStream.push(templateFilter);
      filteredStream.push(os);

      // process the template
      boost::iostreams::copy(*pIfs, filteredStream, 128);
   }
   catch(const std::exception& e)
   {
      Error error = systemError(boost::system::errc::io_error,
                                ERROR_LOCATION);
      error.addProperty("what", e.what());
      error.addProperty("template-path", templatePath);
      return error;
   }

   return Success();
}

bool isRequestFromSuperuser(const core::http::Request& request)
{
   return request.headerValue(kAdminSuperuserHeader) == "1";
}

bool canLoginAsUser(const http::Request &request)
{
   return request.headerValue(kAdminLoginAsUserHeader) == "1";
}

} // namespace utils
} // namespace admin



