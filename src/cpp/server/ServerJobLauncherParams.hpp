/*
 * ServerJobLauncherParams.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#ifndef SERVER_JOB_LAUNCHER_PARAMS_HPP
#define SERVER_JOB_LAUNCHER_PARAMS_HPP

#include <shared_core/json/Json.hpp>

#include "job_launcher/Job.hpp"

namespace rstudio {
namespace server {
namespace job_launcher {

class LaunchParameters
{
public:
   LaunchParameters();
   LaunchParameters(const std::string& cluster,
                    const std::string& containerImage,
                    const std::string& name,
                    const std::vector<rstudio::job_launcher::impls::PlacementConstraint>& constraints,
                    const std::vector<rstudio::job_launcher::impls::ResourceLimit>& limits,
                    const std::vector<std::string>& queues,
                    const std::string& resourceProfile,
                    const std::string& awsRoleArn = std::string(),
                    const std::string& databricksInstance = std::string(),
                    const std::string& snowflakeAccount = std::string(),
                    const std::string& snowflakeRole = std::string());

   core::json::Object toJson() const;
   static core::Error fromJson(const core::json::Object &params, LaunchParameters *pOut);

   std::string cluster() const;
   std::string containerImage() const;
   std::string name() const;
   std::vector<rstudio::job_launcher::impls::PlacementConstraint> constraints() const;
   std::vector<rstudio::job_launcher::impls::ResourceLimit> limits() const;
   std::vector<std::string> queues() const;
   std::string resourceProfile() const { return resourceProfile_; };
   std::string awsRoleArn() const { return awsRoleArn_; };
   std::string databricksInstance() const { return databricksInstance_; };
   std::string snowflakeAccount() const { return snowflakeAccount_; };
   std::string snowflakeRole() const { return snowflakeRole_; };

private:
   void applyDefaults();

   std::string cluster_;
   std::string containerImage_;
   std::string name_;
   std::vector<rstudio::job_launcher::impls::PlacementConstraint> constraints_;
   std::vector<rstudio::job_launcher::impls::ResourceLimit> limits_;
   std::vector<std::string> queues_;
   std::string resourceProfile_;
   std::string awsRoleArn_;
   std::string databricksInstance_;
   std::string snowflakeAccount_;
   std::string snowflakeRole_;
};

} // namespace job_launcher
} // namespace server
} // namespace rstudio

#endif
