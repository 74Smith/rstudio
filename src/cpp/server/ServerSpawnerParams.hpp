/*
 * ServerSpawnerParams.hpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

#ifndef SERVER_SPAWNER_PARAMS_HPP
#define SERVER_SPAWNER_PARAMS_HPP

#include <core/json/RapidJson.hpp>

#include <impls/Job.hpp>

namespace rstudio {
namespace server {
namespace spawner {

class LaunchParameters
{
public:
   LaunchParameters();

   core::rapid_json::Object toJson() const;
   static core::Error fromJson(const core::rapid_json::Object &params, LaunchParameters *pOut);

   std::string cluster() const;
   std::string containerImage() const;
   std::string name() const;
   std::vector<rstudio::spawner::impls::PlacementConstraint> constraints() const;
   std::vector<rstudio::spawner::impls::ResourceLimit> limits() const;
   
private:
   void applyDefaults();

   std::string cluster_;
   std::string containerImage_;
   std::string name_;
   std::vector<rstudio::spawner::impls::PlacementConstraint> constraints_;
   std::vector<rstudio::spawner::impls::ResourceLimit> limits_;
};

} // namespace spawner
} // namespace server
} // namespace rstudio

#endif
