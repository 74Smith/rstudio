/*
* SlurmCommand.cpp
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

#include "SlurmCommand.hpp"

#include <shared_core/FilePath.hpp>

#include "SlurmApi.hpp"
#include "Options.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

const SlurmCommand SlurmCommands::Batch         = SlurmCommand("sbatch", { "--ntasks=1", "--parsable", "--no-requeue" });
const SlurmCommand SlurmCommands::Cancel        = SlurmCommand("scancel");
const SlurmCommand SlurmCommands::Control       = SlurmCommand("scontrol", { "--oneliner", });
const SlurmCommand SlurmCommands::Queue         = SlurmCommand("squeue", { "--noheader", "--state=all" });
const SlurmCommand SlurmCommands::Partitions    = SlurmCommand("sinfo", { "--noheader", "--format=%R" });
const SlurmCommand SlurmCommands::Stat          = SlurmCommand("sstat", { "--noheader", "--format=AveCpu,AveVMSize,AveRSS", "--parsable2" });

const SlurmOption BatchOptions::Comment      = SlurmOption("--comment");
const SlurmOption BatchOptions::CpuCount     = SlurmOption("--cpus-per-task");
const SlurmOption BatchOptions::Error        = SlurmOption("--error");
const SlurmOption BatchOptions::JobName      = SlurmOption("--job-name");
const SlurmOption BatchOptions::Memory       = SlurmOption("--mem");
const SlurmOption BatchOptions::Output       = SlurmOption("--output");
const SlurmOption BatchOptions::Partitions   = SlurmOption("--partition");
const SlurmOption BatchOptions::User         = SlurmOption("--uid");
const SlurmOption BatchOptions::WorkingDir   = SlurmOption("--chdir");

const SlurmOption CancelOptions::State       = SlurmOption("--state");

const SlurmOption ControlOptions::Config     = SlurmOption("config");
const SlurmOption ControlOptions::Jobs       = SlurmOption("job");
const SlurmOption ControlOptions::Node       = SlurmOption("node");
const SlurmOption ControlOptions::Resume     = SlurmOption("resume");
const SlurmOption ControlOptions::Show       = SlurmOption("show");
const SlurmOption ControlOptions::Suspend    = SlurmOption("suspend");
const SlurmOption ControlOptions::Version    = SlurmOption("--version");

const SlurmOption QueueOptions::ShortFormat  = SlurmOption("--format=" + JobField::Id + "=%i " + JobField::Name + "=%j " + JobField::User + "=%u");
// MAINTENANCE NOTE: Updating LongFormat requires an update to parseLongSummary in SlurmObjectHelpers.cpp
const SlurmOption QueueOptions::LongFormat   = SlurmOption("--Format=jobid,name:500,username,state,reason:50,submittime,eligibletime,lastschedeval,starttime,endtime,exit_code:10,nodelist");
const SlurmOption QueueOptions::User         = SlurmOption("--user");
const SlurmOption QueueOptions::JobId        = SlurmOption("--jobs");

const SlurmOption StatOptions::Job           = SlurmOption("--job");

std::string SlurmCommand::command() const
{
   using rstudio::core::FilePath;
   FilePath slurmBinPath = options().slurmBinPath();
   if (!slurmBinPath.isEmpty())
      return slurmBinPath.completePath(cmd_).getAbsolutePath();

   return cmd_;
}

std::vector<std::string>& SlurmCommand::args()
{
   return args_;
}

const std::vector<std::string>& SlurmCommand::args() const
{
   return args_;
}

std::string& SlurmCommand::stdin()
{
   return stdin_;
}

const std::string& SlurmCommand::stdin() const
{
   return stdin_;
}

std::string SlurmCommand::formatAsString() const
{
   std::string output;
   for (std::string arg: args())
   {
      if (output.empty())
         output = arg;
      else
         output += ", " + arg;
   }

   if (!output.empty())
      output = command() + " with arguments [" + output + "]";
   else
      output = command();

   if (!stdin().empty())
   {
      if (!args().empty())
         output += " and";
      else
         output += " with";

      output += " input \"" + stdin() + "\"";
   }

   return output;
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
