/*
* SlurmObjectHelpers.cpp
*
* Copyright (C) 2019 by RStudio, Inc.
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

#include "SlurmObjectHelpers.hpp"

#include <core/SafeConvert.hpp>

#include "Constants.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

void jobToSlurmJobObject(JobPtr pJob, bool setUser, SlurmJob* slurmJob)
{
   assert(slurmJob);

   // Set up the sh script as stdIn.
   std::string* cmd;
   if (!pJob->exe.empty())
      cmd = &pJob->exe;
   else
      cmd = &pJob->command;
   slurmJob->stdIn = "#!/bin/sh\nsrun " + *cmd;

   for (std::string arg: pJob->args)
      slurmJob->stdIn += " " + arg;

   if (!pJob->stdin.empty())
      slurmJob->stdIn +=  kStdinEscapeStart + pJob->stdin + kStdinEscapeEnd;

   // Set up args. There should always be only one task and the outut should always be parsable.
   slurmJob->sbatchArgs.push_back(kSlurmOneTask);
   slurmJob->sbatchArgs.push_back(kSlurmParsable);

   std::string tagsStr;
   for (std::string tag: pJob->tags)
   {
      if (tagsStr.empty())
         tagsStr = kTagsStart + tag;
      else
         tagsStr += kComma + tag;
   }

   // There should always be a name. One will be set before calling this function if the user didn't
   // specify it.
   slurmJob->sbatchArgs.push_back(kSlurmJobName + pJob->name + "-" + tagsStr);

   // If job name wasn't specified by the user, one should be generated before this is called.

   if (setUser)
      slurmJob->sbatchArgs.push_back(kSlurmUser + pJob->user);

   if (!pJob->queues.empty())
   {
      std::string partitionArg;
      for (std::string queue: pJob->queues)
      {
         if (partitionArg.empty())
            partitionArg = kSlurmQueues + queue;
         else
            partitionArg = kComma + queue;
      }
      slurmJob->sbatchArgs.push_back(partitionArg);
   }

   if (!pJob->workingDirectory.empty())
      slurmJob->sbatchArgs.push_back(kSlurmWorkingDir + pJob->workingDirectory);

   if (!pJob->resourceLimits.empty())
   {
      for (ResourceLimit limit: pJob->resourceLimits)
      {
         // Slurm does not accept fractional values - floor the value.
         // TODO log warning if 0 != fractional part?
         std::string value;
         if (limit.value.find('.') != std::string::npos)
            value = limit.value.substr(0, limit.value.find('.'));
         else
            value = limit.value;

         // All memory resource limit values are indicated in MB.
         if (limit.type == ResourceLimit::Type::CpuCount)
            slurmJob->sbatchArgs.push_back(kSlurmCpuCores + value);
         else if (limit.type == ResourceLimit::Type::Memory)
            slurmJob->sbatchArgs.push_back(kSlurmMemory + value);
      }
   }

   if (!pJob->stdoutFile.empty())
      slurmJob->sbatchArgs.push_back(kSlurmOutput + pJob->stdoutFile);
   else
      slurmJob->sbatchArgs.push_back(kSlurmOutput +  pJob->name + kDefaultOutputFilePostfix);

   if (!pJob->stderrFile.empty())
      slurmJob->sbatchArgs.push_back(kSlurmError + pJob->stderrFile);
   else
      slurmJob->sbatchArgs.push_back(kSlurmError + pJob->name + kDefaultErrorFilePostfix);
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
