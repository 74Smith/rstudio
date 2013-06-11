/*
 * AdminTemplates.cpp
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

#include <admin/AdminTemplates.hpp>

#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/FileSerializer.hpp>
#include <core/text/TemplateFilter.hpp>

#include "AdminOptions.hpp"

using namespace core;

namespace admin {

Error renderTemplate(const std::string& name,
                     const std::map<std::string, std::string> &vars,
                     std::string* pOutput)
{
   // determine path to template
   FilePath wwwPath = admin::options().wwwPath();
   FilePath templatePath = wwwPath.childPath("templates/" + name);

   // create template filter and render it
   text::TemplateFilter filter(vars);
   return core::readStringFromFile(templatePath, filter, pOutput);
}

} // namespace admin



