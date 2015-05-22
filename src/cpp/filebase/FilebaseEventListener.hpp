/*
 * FilebaseEventListener.hpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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

#include <boost/function.hpp>

#include <core/json/Json.hpp>

namespace rstudio {

class FilebaseEventListener
{
public:
   FilebaseEventListener(boost::function<void(core::json::Value)>,
                         bool once);
   void fire(core::json::Value data);
   bool isExpired();

private:
   boost::function<void(core::json::Value)> callback_;
   bool once_;
   bool fired_;
};

}
