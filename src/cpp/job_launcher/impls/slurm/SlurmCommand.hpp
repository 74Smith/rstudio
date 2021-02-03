/*
* SlurmCommand.hpp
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

#ifndef LAUNCHER_IMPLS_SLURM_SLURMCOMMAND_HPP
#define LAUNCHER_IMPLS_SLURM_SLURMCOMMAND_HPP

#include <string>
#include <vector>

#include "SlurmApi.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

struct SlurmCommand
{
   friend struct SlurmCommands;

   SlurmCommand() = default;

   explicit SlurmCommand(std::string command) :
      cmd_(std::move(command)) {};

   SlurmCommand(std::string command, std::vector<std::string> args) :
      cmd_(std::move(command)),
      args_(std::move(args))
   { };

   std::string command() const;
   std::vector<std::string>& args();
   const std::vector<std::string>& args() const;
   std::string escapedArgs() const;
   std::string& stdin();
   const std::string& stdin() const;
   std::string formatAsString() const;

private:
   std::string cmd_;
   std::vector<std::string> args_;
   std::string stdin_;
};

struct SlurmCommands
{
   static const SlurmCommand& Batch();
   static const SlurmCommand& Cancel();
   static const SlurmCommand& Control();
   static const SlurmCommand& Partitions();
   static const SlurmCommand& Queue();
   // Note: The run command uses the same options as the batch command.
   static const SlurmCommand& Run();
   static const SlurmCommand& Stat();
};

struct SlurmOption
{
   friend struct BatchOptions;
   friend struct CancelOptions;
   friend struct ControlOptions;
   friend struct QueueOptions;
   friend struct StatOptions;

   const std::string& toString() const
   {
      return option_;
   };

   std::string toString(const std::string& value) const
   {
      return option_ + "=" + value;
   };

   std::string toString(const std::vector<std::string>& values) const
   {
      std::string output;
      for (const std::string& value: values)
      {
         if (output.empty())
            output = option_ + "=" + value;
         else
            output += "," + value;
      }

      return output;
   }

private:
   explicit SlurmOption(std::string option) :
      option_(std::move(option)) {};

   const std::string option_;
};

struct BatchOptions
{
   static const SlurmOption& Comment();
   static const SlurmOption& CpuCount();
   static const SlurmOption& Error();
   static const SlurmOption& Gres();
   static const SlurmOption& GpuCount();
   static const SlurmOption& Group();
   static const SlurmOption& JobName();
   static const SlurmOption& Memory();
   static const SlurmOption& NoRequeue();
   static const SlurmOption& Output();
   static const SlurmOption& Partitions();
   static const SlurmOption& User();
   static const SlurmOption& WorkingDir();
};

struct CancelOptions
{
   static const SlurmOption& State();
};

struct ControlOptions
{
   static const SlurmOption& Config();
   static const SlurmOption& Jobs();
   static const SlurmOption& Node();
   static const SlurmOption& Resume();
   static const SlurmOption& Show();
   static const SlurmOption& Suspend();
   static const SlurmOption& Version();
};

struct QueueOptions
{
   static const SlurmOption& ShortFormat();
   static const SlurmOption& LongFormat();
   static const SlurmOption& User();
   static const SlurmOption& JobId();
};

struct StatOptions
{
   static const SlurmOption& Job();
};


} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
