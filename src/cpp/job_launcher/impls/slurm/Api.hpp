/*
 * Api.hpp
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

#ifndef LAUNCHER_IMPLS_SLURM_API_HPP
#define LAUNCHER_IMPLS_SLURM_API_HPP

#include <impls/ApiBase.hpp>

#include <boost/asio/deadline_timer.hpp>

#include <core/FilePath.hpp>

#include <impls/FrameworkCommunicator.hpp>


namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

using namespace plugins;
namespace json = core::rapid_json;

class Api : public ApiBase
{
public:
   Api(boost::shared_ptr<IFrameworkCommunicator> comms);

   virtual ~Api() {}

   virtual core::Error init();

protected:
    virtual JobStatusNotifierPtr createJobStatusNotifier();
    virtual JobRepositoryPtr createJobRepository();
};

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
