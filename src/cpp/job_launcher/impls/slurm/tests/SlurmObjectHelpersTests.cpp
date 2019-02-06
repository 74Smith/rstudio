/*
* SlurmObjectHelperTests.cpp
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

#include "../SlurmApi.hpp"
#include "../SlurmError.hpp"
#include "../SlurmObjectHelpers.hpp"

#include <tests/TestThat.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

context("SlurmObjectHelpersTests")
{
   test_that("Can parse a Slurm Job")
   {
      const std::string slurmJobStr =
         "JobId=185 JobName=rsl-aG9zdG5hbWU=-us=420ba1bc7718443298e05e942cea56d7 UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901615 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:02:12 EligibleTime=2019-02-05T23:02:12 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:02:12 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser3/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/hostname-185.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/hostname-185.out Power=";

      JobDesc job;
      Error error = parseSlurmJob(slurmJobStr, &job);
      REQUIRE(!error);

      CHECK(job[JobField::Command] == "/rstudio-test/slurm/home/slurmUser3/hostname.sh");
      CHECK(job[JobField::EligibleTime] == "2019-02-05T23:02:12");
      CHECK(job[JobField::EndTime] == "Unknown");
      CHECK(job[JobField::ErrorFile] == "/rstudio-test/slurm/home/slurmUser3/hostname-185.err");
      CHECK(job[JobField::ExitCode] == "0:0");
      CHECK(job[JobField::Id] == "185");
      CHECK(job[JobField::Input] == "/dev/null");
      CHECK(job[JobField::LastCheckTime] == "2019-02-05T23:02:12");
      CHECK(job[JobField::Name] == "rsl-aG9zdG5hbWU=-us=420ba1bc7718443298e05e942cea56d7");
      CHECK(job[JobField::NodeList] == "(null)");
      CHECK(job[JobField::OutputFile] == "/rstudio-test/slurm/home/slurmUser3/hostname-185.out");
      CHECK(job[JobField::Partition] == "main");
      CHECK(job[JobField::Reason] == "PartitionNodeLimit");
      CHECK(job[JobField::StartTime] == "Unknown");
      CHECK(job[JobField::State] == "PENDING");
      CHECK(job[JobField::SubmitTime] == "2019-02-05T23:02:12");
      CHECK(job[JobField::User] == "slurmUser3(6002)");
      CHECK(job[JobField::WorkingDir] == "/rstudio-test/slurm/home/slurmUser3");
   }

   test_that("Fail to parse non-RStudio Slurm Job")
   {
      const std::string slurmJobStr =
         "JobId=185 JobName=hostname UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901615 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:02:12 EligibleTime=2019-02-05T23:02:12 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:02:12 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser3/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/hostname-185.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/hostname-185.out Power=";

      JobDesc job;
      Error error = parseSlurmJob(slurmJobStr, &job);
      CHECK(!!error);
      CHECK(error.code().value() == errc::InvalidResponse);
   }

   test_that("Fail to parse invalid Slurm Job")
   {
      const std::string slurmJobStr = "JobId=185 JobName=rsl-aG9zdG5hbWU=-us=420ba1bc7718443298e05e942cea56d7 UserId=slurmUser3(6002)";

      JobDesc job;
      Error error = parseSlurmJob(slurmJobStr, &job);
      CHECK(!!error);
      CHECK(error.code().value() == errc::InvalidResponse);
   }

   test_that("Can parse short Slurm Job Summary")
   {
      const std::string slurmJobStr =
         "JobId=185 JobName=rsl-aG9zdG5hbWU=-us=420ba1bc7718443298e05e942cea56d7 UserId=slurmUser3(6002)";

      JobDesc job;
      Error error = parseSlurmJobSummary(slurmJobStr, &job);
      REQUIRE(!error);

      CHECK(job[JobField::Id] == "185");
      CHECK(job[JobField::Name] == "rsl-aG9zdG5hbWU=-us=420ba1bc7718443298e05e942cea56d7");
      CHECK(job[JobField::User] == "slurmUser3(6002)");
   }

   test_that("Can parse long Slurm Job Summary")
   {
      const std::string slurmJobStr =
         "JobId=185 JobName=rsl-aG9zdG5hbWU=-us=420ba1bc7718443298e05e942cea56d7 UserId=slurmUser3(6002) JobState=PENDING Reason=PartitionNodeLimit SubmitTime=2019-02-05T23:02:12";

      JobDesc job;
      Error error = parseSlurmJobSummary(slurmJobStr, &job);
      REQUIRE(!error);

      CHECK(job[JobField::Id] == "185");
      CHECK(job[JobField::Name] == "rsl-aG9zdG5hbWU=-us=420ba1bc7718443298e05e942cea56d7");
      CHECK(job[JobField::User] == "slurmUser3(6002)");
      CHECK(job.find(JobField::State) != job.end());
      CHECK(job[JobField::State] == "PENDING");
      CHECK(job.find(JobField::Reason) != job.end());
      CHECK(job[JobField::Reason] == "PartitionNodeLimit");
      CHECK(job.find(JobField::SubmitTime) != job.end());
      CHECK(job[JobField::SubmitTime] == "2019-02-05T23:02:12");
   }

   test_that("Fail to parse non-RStudio Slurm Job Summary")
   {
      const std::string slurmJobStr = "JobId=185 JobName=hostname UserId=slurmUser3(6002)";

      JobDesc job;
      Error error = parseSlurmJobSummary(slurmJobStr, &job);
      CHECK(!!error);
      CHECK(error.code().value() == errc::InvalidResponse);
   }

   test_that("Fail to parse invalid Slurm Job Summary")
   {
      const std::string slurmJobStr =
         "JobId=185 JobName=rsl-aG9zdG5hbWU=-us=420ba1bc7718443298e05e942cea56d7 JobState=PENDING Reason=PartitionNodeLimit SubmitTime=2019-02-05T23:02:12";

      JobDesc job;
      Error error = parseSlurmJobSummary(slurmJobStr, &job);
      CHECK(!!error);
      CHECK(error.code().value() == errc::InvalidResponse);
   }

   test_that("Can parse Slurm Job List")
   {
      const std::string slurmJobListStr =
         "JobId=185 JobName=rsl-aG9zdG5hbWU=-us=420ba1bc7718443298e05e942cea56d7 UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901615 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:02:12 EligibleTime=2019-02-05T23:02:12 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:02:12 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser3/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/hostname-185.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/hostname-185.out Power=\n"
         "JobId=186 JobName=rsl-aG9zdG5hbWU=-us=75f265060fc74adb92b5233714d665cc-tags=rstudio UserId=slurmUser2(6001) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901614 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:03:14 EligibleTime=2019-02-05T23:03:14 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:03:14 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser2/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser2 StdErr=/rstudio-test/slurm/home/slurmUser2/hostname-186.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser2/hostname-186.out Power=\n"
         "JobId=187 JobName=rsl-aG9zdG5hbWU=-us=e53ccc2ab4d74c8595596a90f3d2831a-tags=rstudio,test,job UserId=slurmUser1(6000) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901613 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:04:09 EligibleTime=2019-02-05T23:04:09 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:04:09 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser1/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser1 StdErr=/rstudio-test/slurm/home/slurmUser1/hostname-187.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser1/hostname-187.out Power=\n"
         "JobId=188 JobName=rsl-cG9zdG1hbiB0ZXN0-us=fed4aeac1dc54fd784262f36c3898dd8-tags=test,submit UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901612 Nice=0 Account=(null) QOS=(null) JobState=COMPLETED Reason=None Dependency=(null) Requeue=0 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:50:10 EligibleTime=2019-02-05T23:50:10 StartTime=2019-02-05T23:50:11 EndTime=2019-02-05T23:50:11 Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:50:11 Partition=main AllocNode:Sid=control:10143 ReqNodeList=(null) ExcNodeList=(null) NodeList=node1 BatchHost=node1 NumNodes=1 NumCPUs=2 NumTasks=1 CPUs/Task=2 ReqB:S:C:T=0:0:*:* TRES=cpu=2,mem=100M,node=1,billing=2 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=2 MinMemoryNode=100M MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=(null) WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/postman test-188.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/postman test-188.out Power=\n"
         "JobId=189 JobName=notRstudioJob UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901612 Nice=0 Account=(null) QOS=(null) JobState=COMPLETED Reason=None Dependency=(null) Requeue=0 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:50:10 EligibleTime=2019-02-05T23:50:10 StartTime=2019-02-05T23:50:11 EndTime=2019-02-05T23:50:11 Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:50:11 Partition=main AllocNode:Sid=control:10143 ReqNodeList=(null) ExcNodeList=(null) NodeList=node1 BatchHost=node1 NumNodes=1 NumCPUs=2 NumTasks=1 CPUs/Task=2 ReqB:S:C:T=0:0:*:* TRES=cpu=2,mem=100M,node=1,billing=2 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=2 MinMemoryNode=100M MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=(null) WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/postman test-188.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/postman test-188.out Power=\n"
         "JobId=190 JobName=missingFields\n";

      JobList jobs;
      Error error = parseSlurmJobs(slurmJobListStr, &jobs);
      REQUIRE(!error);

      // Only the first 4 jobs should show up.
      CHECK(jobs.size() == 4);

      // Validate 185
      CHECK(jobs.find("185") != jobs.end());
      CHECK(jobs["185"][JobField::Command] == "/rstudio-test/slurm/home/slurmUser3/hostname.sh");
      CHECK(jobs["185"][JobField::EligibleTime] == "2019-02-05T23:02:12");
      CHECK(jobs["185"][JobField::EndTime] == "Unknown");
      CHECK(jobs["185"][JobField::ErrorFile] == "/rstudio-test/slurm/home/slurmUser3/hostname-185.err");
      CHECK(jobs["185"][JobField::ExitCode] == "0:0");
      CHECK(jobs["185"][JobField::Id] == "185");
      CHECK(jobs["185"][JobField::Input] == "/dev/null");
      CHECK(jobs["185"][JobField::LastCheckTime] == "2019-02-05T23:02:12");
      CHECK(jobs["185"][JobField::Name] == "rsl-aG9zdG5hbWU=-us=420ba1bc7718443298e05e942cea56d7");
      CHECK(jobs["185"][JobField::NodeList] == "(null)");
      CHECK(jobs["185"][JobField::OutputFile] == "/rstudio-test/slurm/home/slurmUser3/hostname-185.out");
      CHECK(jobs["185"][JobField::Partition] == "main");
      CHECK(jobs["185"][JobField::Reason] == "PartitionNodeLimit");
      CHECK(jobs["185"][JobField::StartTime] == "Unknown");
      CHECK(jobs["185"][JobField::State] == "PENDING");
      CHECK(jobs["185"][JobField::SubmitTime] == "2019-02-05T23:02:12");
      CHECK(jobs["185"][JobField::User] == "slurmUser3(6002)");
      CHECK(jobs["185"][JobField::WorkingDir] == "/rstudio-test/slurm/home/slurmUser3");

      // Validate 186
      CHECK(jobs.find("186") != jobs.end());
      CHECK(jobs["186"][JobField::Command] == "/rstudio-test/slurm/home/slurmUser2/hostname.sh");
      CHECK(jobs["186"][JobField::EligibleTime] == "2019-02-05T23:03:14");
      CHECK(jobs["186"][JobField::EndTime] == "Unknown");
      CHECK(jobs["186"][JobField::ErrorFile] == "/rstudio-test/slurm/home/slurmUser2/hostname-186.err");
      CHECK(jobs["186"][JobField::ExitCode] == "0:0");
      CHECK(jobs["186"][JobField::Id] == "186");
      CHECK(jobs["186"][JobField::Input] == "/dev/null");
      CHECK(jobs["186"][JobField::LastCheckTime] == "2019-02-05T23:03:14");
      CHECK(jobs["186"][JobField::Name] == "rsl-aG9zdG5hbWU=-us=75f265060fc74adb92b5233714d665cc-tags=rstudio");
      CHECK(jobs["186"][JobField::NodeList] == "(null)");
      CHECK(jobs["186"][JobField::OutputFile] == "/rstudio-test/slurm/home/slurmUser2/hostname-186.out");
      CHECK(jobs["186"][JobField::Partition] == "main");
      CHECK(jobs["186"][JobField::Reason] == "PartitionNodeLimit");
      CHECK(jobs["186"][JobField::StartTime] == "Unknown");
      CHECK(jobs["186"][JobField::State] == "PENDING");
      CHECK(jobs["186"][JobField::SubmitTime] == "2019-02-05T23:03:14");
      CHECK(jobs["186"][JobField::User] == "slurmUser2(6001)");
      CHECK(jobs["186"][JobField::WorkingDir] == "/rstudio-test/slurm/home/slurmUser2");

      // Validate 187
      CHECK(jobs.find("187") != jobs.end());
      CHECK(jobs["187"][JobField::Command] == "/rstudio-test/slurm/home/slurmUser1/hostname.sh");
      CHECK(jobs["187"][JobField::EligibleTime] == "2019-02-05T23:04:09");
      CHECK(jobs["187"][JobField::EndTime] == "Unknown");
      CHECK(jobs["187"][JobField::ErrorFile] == "/rstudio-test/slurm/home/slurmUser1/hostname-187.err");
      CHECK(jobs["187"][JobField::ExitCode] == "0:0");
      CHECK(jobs["187"][JobField::Id] == "187");
      CHECK(jobs["187"][JobField::Input] == "/dev/null");
      CHECK(jobs["187"][JobField::LastCheckTime] == "2019-02-05T23:04:09");
      CHECK(jobs["187"][JobField::Name] == "rsl-aG9zdG5hbWU=-us=e53ccc2ab4d74c8595596a90f3d2831a-tags=rstudio,test,job");
      CHECK(jobs["187"][JobField::NodeList] == "(null)");
      CHECK(jobs["187"][JobField::OutputFile] == "/rstudio-test/slurm/home/slurmUser1/hostname-187.out");
      CHECK(jobs["187"][JobField::Partition] == "main");
      CHECK(jobs["187"][JobField::Reason] == "PartitionNodeLimit");
      CHECK(jobs["187"][JobField::StartTime] == "Unknown");
      CHECK(jobs["187"][JobField::State] == "PENDING");
      CHECK(jobs["187"][JobField::SubmitTime] == "2019-02-05T23:04:09");
      CHECK(jobs["187"][JobField::User] == "slurmUser1(6000)");
      CHECK(jobs["187"][JobField::WorkingDir] == "/rstudio-test/slurm/home/slurmUser1");

      // Validate 188
      CHECK(jobs.find("188") != jobs.end());
      CHECK(jobs["188"][JobField::Command] == "(null)");
      CHECK(jobs["188"][JobField::EligibleTime] == "2019-02-05T23:50:10");
      CHECK(jobs["188"][JobField::EndTime] == "2019-02-05T23:50:11");
      CHECK(jobs["188"][JobField::ErrorFile] == "/rstudio-test/slurm/home/slurmUser3/postman test-188.err");
      CHECK(jobs["188"][JobField::ExitCode] == "0:0");
      CHECK(jobs["188"][JobField::Id] == "188");
      CHECK(jobs["188"][JobField::Input] == "/dev/null");
      CHECK(jobs["188"][JobField::LastCheckTime] == "2019-02-05T23:50:11");
      CHECK(jobs["188"][JobField::Name] == "rsl-cG9zdG1hbiB0ZXN0-us=fed4aeac1dc54fd784262f36c3898dd8-tags=test,submit");
      CHECK(jobs["188"][JobField::NodeList] == "node1");
      CHECK(jobs["188"][JobField::OutputFile] == "/rstudio-test/slurm/home/slurmUser3/postman test-188.out");
      CHECK(jobs["188"][JobField::Partition] == "main");
      CHECK(jobs["188"][JobField::Reason] == "None");
      CHECK(jobs["188"][JobField::StartTime] == "2019-02-05T23:50:11");
      CHECK(jobs["188"][JobField::State] == "COMPLETED");
      CHECK(jobs["188"][JobField::SubmitTime] == "2019-02-05T23:50:10");
      CHECK(jobs["188"][JobField::User] == "slurmUser3(6002)");
      CHECK(jobs["188"][JobField::WorkingDir] == "/rstudio-test/slurm/home/slurmUser3");
   }

   test_that("Can parse short Slurm Job Summary List")
   {
      const std::string slurmJobListStr =
         "JobId=185 JobName=rsl-aG9zdG5hbWU=-us=420ba1bc7718443298e05e942cea56d7 UserId=slurmUser3(6002)\n"
         "JobId=186 JobName=rsl-aG9zdG5hbWU=-us=75f265060fc74adb92b5233714d665cc-tags=rstudio UserId=slurmUser2(6001)\n"
         "JobId=187 JobName=rsl-aG9zdG5hbWU=-us=e53ccc2ab4d74c8595596a90f3d2831a-tags=rstudio,test,job UserId=slurmUser1(6000)\n"
         "JobId=188 JobName=rsl-cG9zdG1hbiB0ZXN0-us=fed4aeac1dc54fd784262f36c3898dd8-tags=test,submit UserId=slurmUser3(6002)\n"
         "JobId=189 JobName=notRstudioJob UserId=slurmUser3(6002)\n"
         "JobId=190 JobName=missingFields\n";

      JobList jobs;
      Error error = parseSlurmJobSummaries(slurmJobListStr, &jobs);
      REQUIRE(!error);

      // Only the first 4 jobs should show up.
      CHECK(jobs.size() == 4);

      // Validate 185
      CHECK(jobs.find("185") != jobs.end());
      CHECK(jobs["185"][JobField::Id] == "185");
      CHECK(jobs["185"][JobField::Name] == "rsl-aG9zdG5hbWU=-us=420ba1bc7718443298e05e942cea56d7");
      CHECK(jobs["185"][JobField::User] == "slurmUser3(6002)");

      // Validate 186
      CHECK(jobs.find("186") != jobs.end());
      CHECK(jobs["186"][JobField::Id] == "186");
      CHECK(jobs["186"][JobField::Name] == "rsl-aG9zdG5hbWU=-us=75f265060fc74adb92b5233714d665cc-tags=rstudio");
      CHECK(jobs["186"][JobField::User] == "slurmUser2(6001)");

      // Validate 187
      CHECK(jobs.find("187") != jobs.end());
      CHECK(jobs["187"][JobField::Id] == "187");
      CHECK(jobs["187"][JobField::Name] == "rsl-aG9zdG5hbWU=-us=e53ccc2ab4d74c8595596a90f3d2831a-tags=rstudio,test,job");
      CHECK(jobs["187"][JobField::User] == "slurmUser1(6000)");

      // Validate 188
      CHECK(jobs.find("188") != jobs.end());
      CHECK(jobs["188"][JobField::Id] == "188");
      CHECK(jobs["188"][JobField::Name] == "rsl-cG9zdG1hbiB0ZXN0-us=fed4aeac1dc54fd784262f36c3898dd8-tags=test,submit");
      CHECK(jobs["188"][JobField::User] == "slurmUser3(6002)");
   }

   test_that("Can parse long Slurm Job Summary List")
   {
      const std::string slurmJobListStr =
         "JobId=185 JobName=rsl-aG9zdG5hbWU=-us=420ba1bc7718443298e05e942cea56d7 UserId=slurmUser3(6002) JobState=PENDING Reason=PartitionNodeLimit SubmitTime=2019-02-05T23:02:12\n"
         "JobId=186 JobName=rsl-aG9zdG5hbWU=-us=75f265060fc74adb92b5233714d665cc-tags=rstudio UserId=slurmUser2(6001) JobState=PENDING Reason=PartitionNodeLimit SubmitTime=2019-02-05T23:03:14\n"
         "JobId=187 JobName=rsl-aG9zdG5hbWU=-us=e53ccc2ab4d74c8595596a90f3d2831a-tags=rstudio,test,job UserId=slurmUser1(6000) JobState=PENDING Reason=PartitionNodeLimit SubmitTime=2019-02-05T23:04:09\n"
         "JobId=188 JobName=rsl-cG9zdG1hbiB0ZXN0-us=fed4aeac1dc54fd784262f36c3898dd8-tags=test,submit UserId=slurmUser3(6002) JobState=COMPLETED Reason=None SubmitTime=2019-02-05T23:50:10\n"
         "JobId=189 JobName=notRstudioJob UserId=slurmUser3(6002) JobState=COMPLETED Reason=None SubmitTime=2019-02-05T23:50:10 \n"
         "JobId=190 JobName=missingFields\n";

      JobList jobs;
      Error error = parseSlurmJobSummaries(slurmJobListStr, &jobs);
      REQUIRE(!error);

      // Only the first 4 jobs should show up.
      CHECK(jobs.size() == 4);

      // Validate 185
      CHECK(jobs.find("185") != jobs.end());
      CHECK(jobs["185"][JobField::Id] == "185");
      CHECK(jobs["185"][JobField::Name] == "rsl-aG9zdG5hbWU=-us=420ba1bc7718443298e05e942cea56d7");
      CHECK(jobs["185"][JobField::Reason] == "PartitionNodeLimit");
      CHECK(jobs["185"][JobField::State] == "PENDING");
      CHECK(jobs["185"][JobField::SubmitTime] == "2019-02-05T23:02:12");
      CHECK(jobs["185"][JobField::User] == "slurmUser3(6002)");

      // Validate 186
      CHECK(jobs.find("186") != jobs.end());
      CHECK(jobs["186"][JobField::Id] == "186");
      CHECK(jobs["186"][JobField::Name] == "rsl-aG9zdG5hbWU=-us=75f265060fc74adb92b5233714d665cc-tags=rstudio");
      CHECK(jobs["186"][JobField::Reason] == "PartitionNodeLimit");
      CHECK(jobs["186"][JobField::State] == "PENDING");
      CHECK(jobs["186"][JobField::SubmitTime] == "2019-02-05T23:03:14");
      CHECK(jobs["186"][JobField::User] == "slurmUser2(6001)");

      // Validate 187
      CHECK(jobs.find("187") != jobs.end());
      CHECK(jobs["187"][JobField::Id] == "187");
      CHECK(jobs["187"][JobField::Name] == "rsl-aG9zdG5hbWU=-us=e53ccc2ab4d74c8595596a90f3d2831a-tags=rstudio,test,job");
      CHECK(jobs["187"][JobField::Reason] == "PartitionNodeLimit");
      CHECK(jobs["187"][JobField::State] == "PENDING");
      CHECK(jobs["187"][JobField::SubmitTime] == "2019-02-05T23:04:09");
      CHECK(jobs["187"][JobField::User] == "slurmUser1(6000)");

      // Validate 188
      CHECK(jobs.find("188") != jobs.end());
      CHECK(jobs["188"][JobField::Id] == "188");
      CHECK(jobs["188"][JobField::Name] == "rsl-cG9zdG1hbiB0ZXN0-us=fed4aeac1dc54fd784262f36c3898dd8-tags=test,submit");
      CHECK(jobs["188"][JobField::Reason] == "None");
      CHECK(jobs["188"][JobField::State] == "COMPLETED");
      CHECK(jobs["188"][JobField::SubmitTime] == "2019-02-05T23:50:10");
      CHECK(jobs["188"][JobField::User] == "slurmUser3(6002)");
   }

   test_that("Can parse empty Slurm Job Lists")
   {
      JobList list;
      Error error = parseSlurmJobs("", &list);
      REQUIRE(!error);
      CHECK(list.size() == 0);

      list.clear();
      error = parseSlurmJobSummaries("", &list);
      REQUIRE(!error);
      CHECK(list.size() == 0);
   }

   test_that("Can convert Slurm Job to Launcher Job")
   {

   }
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
