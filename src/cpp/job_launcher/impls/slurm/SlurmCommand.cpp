/*
* SlurmCommand.cpp
*
* Copyright (C) 2021 by RStudio, PBC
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

#include <core/system/ShellUtils.hpp>

#include <shared_core/FilePath.hpp>

#include "SlurmApi.hpp"
#include "Options.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

const SlurmCommand& SlurmCommands::Batch()
{
   static const SlurmCommand batch = SlurmCommand("sbatch", { "--ntasks=1", "--nodes=1", "--parsable" });
   return batch;
}

const SlurmCommand& SlurmCommands::Cancel()
{
   static const SlurmCommand cancel = SlurmCommand("scancel");
   return cancel;
}

const SlurmCommand& SlurmCommands::Control()
{
   static const SlurmCommand control = SlurmCommand("scontrol", { "--oneliner" });
   return control;
}

const SlurmCommand& SlurmCommands::Partitions()
{
   static const SlurmCommand partitions = SlurmCommand("sinfo", { "--noheader", "--format=%R" });
   return partitions;
}

const SlurmCommand& SlurmCommands::Queue()
{
   static const SlurmCommand queue = SlurmCommand("squeue", { "--noheader", "--state=all" });
   return queue;
}

const SlurmCommand& SlurmCommands::Run()
{
   static const SlurmCommand run = SlurmCommand("srun");
   return run;
}

const SlurmCommand& SlurmCommands::Stat()
{
   static const SlurmCommand stat = SlurmCommand("sstat", { "--noheader", "--format=AveCpu,AveVMSize,AveRSS", "--parsable2" });
   return stat;
}

const SlurmOption& BatchOptions::Comment()
{
   static const SlurmOption comment = SlurmOption("--comment");
   return comment;
}

const SlurmOption& BatchOptions::CpuCount()
{
   static const SlurmOption cpuCount = SlurmOption("--cpus-per-task");
   return cpuCount;
}

const SlurmOption& BatchOptions::Error()
{
   static const SlurmOption error = SlurmOption("--error");
   return error;
}

const SlurmOption& BatchOptions::Gres()
{
   static const SlurmOption gres = SlurmOption("--gres");
   return gres;
}

const SlurmOption& BatchOptions::Group()
{
   static const SlurmOption group = SlurmOption("--gid");
   return group;
}

const SlurmOption& BatchOptions::GpuCount()
{
   static const SlurmOption gpus = SlurmOption("--gpus");
   return gpus;
}

const SlurmOption& BatchOptions::JobName()
{
   static const SlurmOption jobName = SlurmOption("--job-name");
   return jobName;

}

const SlurmOption& BatchOptions::Memory()
{
   static const SlurmOption memory = SlurmOption("--mem");
   return memory;
}

const SlurmOption& BatchOptions::NoRequeue()
{
   static const SlurmOption noRequeue = SlurmOption("--no-requeue");
   return noRequeue;
}

const SlurmOption& BatchOptions::Output()
{
   static const SlurmOption output = SlurmOption("--output");
   return output;
}

const SlurmOption& BatchOptions::Partitions()
{
   static const SlurmOption partitions = SlurmOption("--partition");
   return partitions;
}

const SlurmOption& BatchOptions::User()
{
   static const SlurmOption user = SlurmOption("--uid");
   return user;
}

const SlurmOption& BatchOptions::WorkingDir()
{
   static const SlurmOption workingDir = SlurmOption("--chdir");
   return workingDir;
}

const SlurmOption& CancelOptions::State()
{
   static const SlurmOption state = SlurmOption("--state");
   return state;
}

const SlurmOption& ControlOptions::Config()
{
   static const SlurmOption config = SlurmOption("config");
   return config;
}
const SlurmOption& ControlOptions::Jobs()
{
   static const SlurmOption jobs = SlurmOption("job");
   return jobs;
}
const SlurmOption& ControlOptions::Node()
{
   static const SlurmOption node = SlurmOption("node");
   return node;
}
const SlurmOption& ControlOptions::Resume()
{
   static const SlurmOption resume = SlurmOption("resume");
   return resume;
}
const SlurmOption& ControlOptions::Show()
{
   static const SlurmOption show = SlurmOption("show");
   return show;
}
const SlurmOption& ControlOptions::Suspend()
{
   static const SlurmOption suspend = SlurmOption("suspend");
   return suspend;
}
const SlurmOption& ControlOptions::Version()
{
   static const SlurmOption version = SlurmOption("--version");
   return version;
}

const SlurmOption& QueueOptions::ShortFormat()
{
   static const SlurmOption shortFormat = SlurmOption("--format=" + JobField::Id + "=%i " + JobField::Name + "=%j " + JobField::User + "=%u");
   return shortFormat;
}

// MAINTENANCE NOTE: Updating LongFormat requires an update to parseLongSummary in SlurmObjectHelpers.cpp
const SlurmOption& QueueOptions::LongFormat()
{
   static const SlurmOption longFormat = SlurmOption("--Format=jobid,name:500,username,state,reason:50,submittime,eligibletime,lastschedeval,starttime,endtime,exit_code:10,nodelist,stdout:500");
   return longFormat;
}

const SlurmOption& QueueOptions::User()
{
   static const SlurmOption user = SlurmOption("--user");
   return user;
}
const SlurmOption& QueueOptions::JobId()
{
   static const SlurmOption jobId = SlurmOption("--jobs");
   return jobId;
}

const SlurmOption& StatOptions::Job()
{
   static const SlurmOption job = SlurmOption("--job");
   return job;
}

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

std::string SlurmCommand::escapedArgs() const
{
   std::string result;
   for (const std::string& arg: args_)
   {
      if (!result.empty())
         result += " ";

      result += core::shell_utils::escape(arg);
   }

   return result;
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
   for (const std::string& arg: args())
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
