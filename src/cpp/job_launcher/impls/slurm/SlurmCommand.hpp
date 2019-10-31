/*
* SlurmCommand.hpp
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
   friend class SlurmCommands;

   SlurmCommand() {};

   SlurmCommand(const std::string& command) :
      cmd_(command) {};

   SlurmCommand(const std::string& command, const std::vector<std::string>& args) :
      cmd_(command),
      args_(args)
   { };

   std::string command() const;
   std::vector<std::string>& args();
   const std::vector<std::string>& args() const;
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
   static const SlurmCommand Batch;
   static const SlurmCommand Cancel;
   static const SlurmCommand Control;
   static const SlurmCommand Partitions;
   static const SlurmCommand Queue;
   static const SlurmCommand Stat;
};

struct SlurmOption
{
   friend class BatchOptions;
   friend class CancelOptions;
   friend class ControlOptions;
   friend class QueueOptions;
   friend class StatOptions;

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
   explicit SlurmOption(const std::string& option) :
      option_(option) {};

   const std::string option_;
};

struct BatchOptions
{
   static const SlurmOption Comment;
   static const SlurmOption CpuCount;
   static const SlurmOption Error;
   static const SlurmOption JobName;
   static const SlurmOption Memory;
   static const SlurmOption Output;
   static const SlurmOption Partitions;
   static const SlurmOption User;
   static const SlurmOption WorkingDir;
};

struct CancelOptions
{
   static const SlurmOption State;
};

struct ControlOptions
{
   static const SlurmOption Config;
   static const SlurmOption Jobs;
   static const SlurmOption Node;
   static const SlurmOption Resume;
   static const SlurmOption Show;
   static const SlurmOption Suspend;
   static const SlurmOption Version;
};

struct QueueOptions
{
   static const SlurmOption ShortFormat;
   static const SlurmOption LongFormat;
   static const SlurmOption Stream;
   static const SlurmOption User;
   static const SlurmOption JobId;
};

struct StatOptions
{
   static const SlurmOption Job;
};


} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
