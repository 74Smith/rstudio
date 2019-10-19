/*
 * PluginMessage.cpp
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

#include <launcher/plugins/PluginMessage.hpp>

#include <core/Log.hpp>
#include <shared_core/SafeConvert.hpp>

namespace rstudio {
namespace job_launcher {
namespace plugins {

using namespace core;

bool PluginMessage::isValid()
{
   if (boost::indeterminate(isCorrectType_))
      isCorrectType_ = isCorrectType();

   if (isValid_ && isCorrectType_)
      return true;

   return false;
}

bool PluginMessage::isCorrectType() const
{
   int type = messageType();
   if (type != messageType_)
   {
      LOG_ERROR_MESSAGE("Attempted to construct message of type " +
                        safe_convert::numberToString<int>(type) +
                        " from message type: " +
                        safe_convert::numberToString<int>(messageType_));
      return false;
   }

   return true;
}

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio

