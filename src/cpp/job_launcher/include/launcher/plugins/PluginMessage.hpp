/*
 * PluginMessage.hpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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

#ifndef LAUNCHER_PLUGINS_PLUGIN_MESSAGE_HPP
#define LAUNCHER_PLUGINS_PLUGIN_MESSAGE_HPP

#include <boost/optional.hpp>
#include <boost/logic/tribool.hpp>

#include <core/Error.hpp>
#include <core/json/RapidJson.hpp>

namespace rstudio {
namespace job_launcher {
namespace plugins {

namespace json = core::rapid_json;

struct PluginMessage
{
public:
   PluginMessage() :
      messageType_(0),
      isCorrectType_(boost::indeterminate),
      isValid_(true) {}

   virtual ~PluginMessage() {}

   virtual int messageType() const = 0;
   virtual bool isValid();

   json::Object data;

protected:
   int messageType_;
   boost::tribool isCorrectType_;
   bool isValid_;

   bool isCorrectType() const;
};

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_PLUGINS_PLUGIN_MESSAGE_HPP

