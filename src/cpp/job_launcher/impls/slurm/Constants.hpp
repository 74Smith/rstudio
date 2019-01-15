/*
* Constants.hpp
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

#ifndef LAUNCHER_IMPLS_SLURM_CONSTANTS_HPP
#define LAUNCHER_IMPLS_SLURM_CONSTANTS_HPP

// Default values
#define kConfDefaultFile "/etc/rstudio/launcher.slurm.conf"
#define kProfilesDefaultFile "/etc/rstudio/launcher.slurm.profiles.conf"
#define kDefaultSshCommand "setsid ssh"
#define kDefaultSshIdFilePostfix ".ssh/id_slurm"
#define kNoDefault ""
#define kDefaultRootUser "root"
#define kDefaultOutputFilePostfix "-%j.out"
#define kDefaultErrorFilePostfix "-%j.err"

// Slurm commands
#define kSlurmPartitionsCmd "sinfo -ho \"%R\""
#define kSlurmSubmitJobCmd "sbatch "

// Submit Job Options
#define kSlurmOneTask "--ntasks=1"
#define kSlurmJobName "--job-name="
#define kSlurmUser "--uid="
#define kSlurmQueues "--partitions="
#define kSlurmWorkingDir "--chdir="
#define kSlurmCpuCores "--cpus-per-task="
#define kSlurmMemory "--mem="
#define kSlurmOutput "--output="
#define kSlurmError "--error="
#define kSlurmParsable "--parsable"

// Submit Job Repsonses
#define kSlurmBadJob "sbatch: error: Batch job submission failed: Requested node configuration is not available"

// Miscellaneous constants
#define kStdinEscape "SrunStdInEscape"
#define kStdinEscapeStart " <<" kStdinEscape "\n"
#define kStdinEscapeEnd "\n" kStdinEscape
#define kTagsStart "tags="
#define kComma ","

#endif
