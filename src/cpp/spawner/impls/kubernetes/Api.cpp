/*
 * Api.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#include <boost/asio.hpp>

#include <core/Algorithm.hpp>
#include <core/DateTime.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/SafeConvert.hpp>
#include <core/StringUtils.hpp>

#include <spawner/Util.hpp>

#include "Api.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace kubernetes {

using namespace core;
using namespace plugins;

Api::Api(const FilePath& scratchPath,
         const boost::posix_time::time_duration& jobExpirationTime,
         const boost::posix_time::time_duration& jobPruneCheckTime,
         boost::shared_ptr<IFrameworkCommunicator> comms) :
   jobExpirationTime_(jobExpirationTime),
   jobPruneCheckTime_(jobPruneCheckTime), comms_(comms)
{
}

Error Api::init()
{

}



} // namespace kubernetes
} // namespace impls
} // namespace spawner
} // namespace rstudio
