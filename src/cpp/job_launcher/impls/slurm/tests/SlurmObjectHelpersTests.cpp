/*
* SlurmObjectHelperTests.cpp
*
* Copyright (C) 2020 by RStudio, PBC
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
#include "../SlurmCommand.hpp"
#include "../SlurmError.hpp"
#include "../SlurmObjectHelpers.hpp"
#include "../SlurmTimeZone.hpp"

#include <boost/date_time.hpp>
#include <boost/shared_ptr.hpp>

#include <impls/Job.hpp>

#include <tests/TestThat.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

static const std::string dummyStr = "dummy";
static boost::asio::io_service ioService;

SlurmTimeZone::SlurmTimeZone(boost::asio::io_service& ioService) :
   slurmServiceUser_(dummyStr),
   refreshTimer_(ioService, boost::posix_time::seconds(1))
{
}

Error SlurmTimeZone::initialize() { return Success(); }

boost::posix_time::ptime SlurmTimeZone::parseTime(const std::string& timeStr)
{
   boost::posix_time::ptime time =
      boost::date_time::parse_delimited_time<boost::posix_time::ptime>(timeStr, 'T');

   return time;
}

Error SlurmTimeZone::setTz() { return Success(); }
Error SlurmTimeZone::getTzFromDate(boost::local_time::time_zone_ptr* pTz) { return Success(); }
Error SlurmTimeZone::getTzFromDiff(boost::posix_time::time_duration* pTdiff) { return Success(); }

test_context("SlurmObjectHelpersTests")
{
   test_that("Can parse a Slurm Job")
   {
      const std::string slurmJobStr =
         "JobId=185 JobName=eNo1xzEOgCAMAEAfZI0giA48pkIDJhYSW/+vi9vdLRfULtqQCRLn+GeSCngXiXC2CIqflETPVsbUmbFleCQ6Ox9ojhSC2Zxb7L7R7Gl3NhH6NYfhBZs4IBE= UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901615 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:02:12 EligibleTime=2019-02-05T23:02:12 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:02:12 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser3/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/hostname-185.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/hostname-185.out Power=";

      JobDesc job;
      std::set<std::string> jobsToSkip;
      Error error = parseSlurmJob(slurmJobStr, &jobsToSkip, &job);
      REQUIRE(!error);

      if (!error)
      {
         CHECK("" == job[JobField::Arguments]);
         CHECK("hostname.sh" == job[JobField::Command]);
         CHECK("2019-02-05T23:02:12" == job[JobField::EligibleTime]);
         CHECK("Unknown" == job[JobField::EndTime]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/hostname-185.err" == job[JobField::ErrorFile]);
         CHECK("" == job[JobField::Exe]);
         CHECK("0:0" == job[JobField::ExitCode]);
         CHECK("185" == job[JobField::Id]);
         CHECK("" == job[JobField::Input]);
         CHECK("2019-02-05T23:02:12" == job[JobField::LastCheckTime]);
         CHECK("hostname" == job[JobField::Name]);
         CHECK("(null)" == job[JobField::NodeList]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/hostname-185.out" == job[JobField::OutputFile]);
         CHECK("main" == job[JobField::Partition]);
         CHECK("PartitionNodeLimit" == job[JobField::Reason]);
         CHECK("Unknown" == job[JobField::StartTime]);
         CHECK("PENDING" == job[JobField::State]);
         CHECK("2019-02-05T23:02:12" == job[JobField::SubmitTime]);
         CHECK("testing,command" == job[JobField::Tags]);
         CHECK("slurmUser3" == job[JobField::User]);
         CHECK("/rstudio-test/slurm/home/slurmUser3" == job[JobField::WorkingDir]);
         CHECK(jobsToSkip.empty());
      }
   }

   test_that("Fail to parse non-RStudio Slurm Job")
   {
      const std::string slurmJobStr =
         "JobId=185 JobName=hostname UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901615 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:02:12 EligibleTime=2019-02-05T23:02:12 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:02:12 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser3/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/hostname-185.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/hostname-185.out Power=";

      JobDesc job;
      std::set<std::string> jobsToSkip;
      Error error = parseSlurmJob(slurmJobStr, &jobsToSkip, &job);
      REQUIRE_FALSE(error);
      CHECK(jobsToSkip.size() == 1);
      CHECK(jobsToSkip.find("185") != jobsToSkip.end());
      CHECK(job.empty());
   }

   test_that("Fail to parse invalid Slurm Job")
   {
      const std::string slurmJobStr = "JobId=185 JobName=eNo1xzEOgCAMAEAfZI0giA48pkIDJhYSW/+vi9vdLRfULtqQCRLn+GeSCngXiXC2CIqflETPVsbUmbFleCQ6Ox9ojhSC2Zxb7L7R7Gl3NhH6NYfhBZs4IBE= UserId=slurmUser3(6002)";

      JobDesc job;
      std::set<std::string> jobsToSkip;
      Error error = parseSlurmJob(slurmJobStr, &jobsToSkip, &job);
      CHECK(error);
      CHECK(errc::InvalidResponse == error.getCode());
      CHECK(jobsToSkip.empty());
   }

   test_that("Can parse short Slurm Job Summary")
   {
      const std::string slurmJobStr =
         "JobId=185 JobName=eNo1xzEOgCAMAEAfZI0giA48pkIDJhYSW/+vi9vdLRfULtqQCRLn+GeSCngXiXC2CIqflETPVsbUmbFleCQ6Ox9ojhSC2Zxb7L7R7Gl3NhH6NYfhBZs4IBE= UserId=slurmUser3(6002)";

      JobDesc job;
      std::set<std::string> jobsToSkip;
      Error error = parseSlurmJobSummary(slurmJobStr, &jobsToSkip, &job);
      REQUIRE(!error);

      if (!error)
      {
         CHECK("" == job[JobField::Arguments]);
         CHECK("hostname.sh" == job[JobField::Command]);
         CHECK("" == job[JobField::Exe]);
         CHECK("185" == job[JobField::Id]);
         CHECK("" == job[JobField::Input]);
         CHECK("hostname" == job[JobField::Name]);
         CHECK("testing,command" == job[JobField::Tags]);
         CHECK("slurmUser3(6002)" == job[JobField::User]);
         CHECK(jobsToSkip.empty());
      }
   }

   test_that("Can parse long Slurm Job Summary")
   {
      const std::string slurmJobStr =
         "185                 eNo1xzEOgCAMAEAfZI0giA48pkIDJhYSW/+vi9vdLRfULtqQCRLn+GeSCngXiXC2CIqflETPVsbUmbFleCQ6Ox9ojhSC2Zxb7L7R7Gl3NhH6NYfhBZs4IBE=                                                                                                                                                                                                                                                                                                                                                                                            slurmUser3          PENDING             PartitionNodeLimit                                2019-02-05T23:02:12 2019-02-05T23:02:12 2019-02-05T23:02:12 Unknown             Unknown             0         ";

      JobDesc job;
      std::set<std::string> jobsToSkip;
      Error error = parseSlurmJobSummary(slurmJobStr, false, &jobsToSkip, &job);
      REQUIRE(!error);

      if (!error)
      {
         CHECK("" == job[JobField::Arguments]);
         CHECK("hostname.sh" == job[JobField::Command]);
         CHECK("2019-02-05T23:02:12" == job[JobField::EligibleTime]);
         CHECK("Unknown" == job[JobField::EndTime]);
         CHECK("" == job[JobField::Exe]);
         CHECK("185" == job[JobField::Id]);
         CHECK("" == job[JobField::Input]);
         CHECK("2019-02-05T23:02:12" == job[JobField::LastCheckTime]);
         CHECK("hostname" == job[JobField::Name]);
         CHECK("PartitionNodeLimit" == job[JobField::Reason]);
         CHECK("Unknown" == job[JobField::StartTime]);
         CHECK("PENDING" == job[JobField::State]);
         CHECK("2019-02-05T23:02:12" == job[JobField::SubmitTime]);
         CHECK("testing,command" == job[JobField::Tags]);
         CHECK("slurmUser3" == job[JobField::User]);
         CHECK("0" == job[JobField::ExitCode]);
         CHECK(jobsToSkip.empty());
      }
   }

   test_that("Fail to parse non-RStudio Slurm Job Summary")
   {
      const std::string slurmJobStr = "JobId=185 JobName=hostname UserId=slurmUser3(6002)";

      JobDesc job;
      std::set<std::string> jobsToSkip;
      Error error = parseSlurmJobSummary(slurmJobStr, &jobsToSkip, &job);
      REQUIRE_FALSE(error);
      CHECK(jobsToSkip.find("185") != jobsToSkip.end());
      CHECK(job.empty());
   }

   test_that("Fail to parse invalid Slurm Job Summary")
   {
      const std::string slurmJobStr =
         "JobId=185 JobName=eNo1xzEOgCAMAEAfZI0giA48pkIDJhYSW/+vi9vdLRfULtqQCRLn+GeSCngXiXC2CIqflETPVsbUmbFleCQ6Ox9ojhSC2Zxb7L7R7Gl3NhH6NYfhBZs4IBE= JobState=PENDING Reason=PartitionNodeLimit SubmitTime=2019-02-05T23:02:12";

      JobDesc job;
      std::set<std::string> jobsToSkip;
      Error error = parseSlurmJobSummary(slurmJobStr, &jobsToSkip, &job);
      CHECK(error);
      CHECK(errc::InvalidResponse == error.getCode());
      CHECK(jobsToSkip.empty());
   }

   test_that("Can parse Slurm Job List")
   {
      const std::string slurmJobListStr =
         "JobId=185 JobName=eNo1xzEOgCAMAEAfZI0giA48pkIDJhYSW/+vi9vdLRfULtqQCRLn+GeSCngXiXC2CIqflETPVsbUmbFleCQ6Ox9ojhSC2Zxb7L7R7Gl3NhH6NYfhBZs4IBE= UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901615 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:02:12 EligibleTime=2019-02-05T23:02:12 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:02:12 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser3/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/hostname-185.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/hostname-185.out Power=\n"
         "JobId=186 JobName=eNo1x0kOgCAMAEA/VIOs8cBjShEhEUgo/F8v3mYGP5A7z4b1AqrR/9k5A46bPZTmYeKnwXPF0mGxdyZJa4QViZzGGE4ZjFTKHTpaa4i2F4X9HRI= UserId=slurmUser2(6001) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901614 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:03:14 EligibleTime=2019-02-05T23:03:14 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:03:14 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser2/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser2 StdErr=/rstudio-test/slurm/home/slurmUser2/hostname-186.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser2/hostname-186.out Power=\n"
         "JobId=187 JobName=eNo1xzEOgCAMAEAfRI2CQBx4DFAVjEBCy/91cbvr9EBqxNWXA2JB92emBL5f5CBXB+w/deKBuQk+iMXdAgxyVp/S6MUsZ7Sbx7DLoKVSdt3QGB3j9AK/dSBl UserId=slurmUser1(6000) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901613 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:04:09 EligibleTime=2019-02-05T23:04:09 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:04:09 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser1/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser1 StdErr=/rstudio-test/slurm/home/slurmUser1/hostname-187.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser1/hostname-187.out Power=\n"
         "JobId=188 JobName=[RStudio Launcher] postman test UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901612 Nice=0 Account=(null) QOS=(null) JobState=COMPLETED Reason=None Dependency=(null) Requeue=0 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:50:10 EligibleTime=2019-02-05T23:50:10 StartTime=2019-02-05T23:50:11 EndTime=2019-02-05T23:50:11 Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:50:11 Partition=main AllocNode:Sid=control:10143 ReqNodeList=(null) ExcNodeList=(null) NodeList=node1 BatchHost=node1 NumNodes=1 NumCPUs=2 NumTasks=1 CPUs/Task=2 ReqB:S:C:T=0:0:*:* TRES=cpu=2,mem=100M,node=1,billing=2 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=2 MinMemoryNode=100M MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=(null) WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/postman test-188.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/postman test-188.out Power=\n"
         "JobId=189 JobName=notRstudioJob UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901612 Nice=0 Account=(null) QOS=(null) JobState=COMPLETED Reason=None Dependency=(null) Requeue=0 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:50:10 EligibleTime=2019-02-05T23:50:10 StartTime=2019-02-05T23:50:11 EndTime=2019-02-05T23:50:11 Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:50:11 Partition=main AllocNode:Sid=control:10143 ReqNodeList=(null) ExcNodeList=(null) NodeList=node1 BatchHost=node1 NumNodes=1 NumCPUs=2 NumTasks=1 CPUs/Task=2 ReqB:S:C:T=0:0:*:* TRES=cpu=2,mem=100M,node=1,billing=2 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=2 MinMemoryNode=100M MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=(null) WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/postman test-188.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/postman test-188.out Power=\n"
         "JobId=190 JobName=missingFields\n";

      JobList jobs;
      std::set<std::string> jobsToSkip;
      Error error = parseSlurmJobs(slurmJobListStr, &jobsToSkip, &jobs);
      REQUIRE(!error);

      // Only the first 4 jobs should show up.
      CHECK(4 == jobs.size());

      // Validate 185
      CHECK(jobs.find("185") != jobs.end());
      if (jobs.find("185") != jobs.end())
      {
         CHECK("" == jobs["185"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["185"][JobField::Command]);
         CHECK("2019-02-05T23:02:12" == jobs["185"][JobField::EligibleTime]);
         CHECK("Unknown" == jobs["185"][JobField::EndTime]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/hostname-185.err" == jobs["185"][JobField::ErrorFile]);
         CHECK("" == jobs["185"][JobField::Exe]);
         CHECK("0:0" == jobs["185"][JobField::ExitCode]);
         CHECK("185" == jobs["185"][JobField::Id]);
         CHECK("" == jobs["185"][JobField::Input]);
         CHECK("2019-02-05T23:02:12" == jobs["185"][JobField::LastCheckTime]);
         CHECK("hostname" == jobs["185"][JobField::Name]);
         CHECK("(null)" == jobs["185"][JobField::NodeList]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/hostname-185.out" == jobs["185"][JobField::OutputFile]);
         CHECK("main" == jobs["185"][JobField::Partition]);
         CHECK("PartitionNodeLimit" == jobs["185"][JobField::Reason]);
         CHECK("Unknown" == jobs["185"][JobField::StartTime]);
         CHECK("PENDING" == jobs["185"][JobField::State]);
         CHECK("2019-02-05T23:02:12" == jobs["185"][JobField::SubmitTime]);
         CHECK("testing,command" == jobs["185"][JobField::Tags]);
         CHECK("slurmUser3" == jobs["185"][JobField::User]);
         CHECK("/rstudio-test/slurm/home/slurmUser3" == jobs["185"][JobField::WorkingDir]);
      }

      // Validate 186
      CHECK(jobs.find("186") != jobs.end());
      if (jobs.find("186") != jobs.end())
      {
         CHECK("" == jobs["186"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["186"][JobField::Command]);
         CHECK("2019-02-05T23:03:14" == jobs["186"][JobField::EligibleTime]);
         CHECK("Unknown" == jobs["186"][JobField::EndTime]);
         CHECK("/rstudio-test/slurm/home/slurmUser2/hostname-186.err" == jobs["186"][JobField::ErrorFile]);
         CHECK("" == jobs["186"][JobField::Exe]);
         CHECK("0:0" == jobs["186"][JobField::ExitCode]);
         CHECK("186" == jobs["186"][JobField::Id]);
         CHECK("" == jobs["186"][JobField::Input]);
         CHECK("2019-02-05T23:03:14" == jobs["186"][JobField::LastCheckTime]);
         CHECK("hostname" == jobs["186"][JobField::Name]);
         CHECK("(null)" == jobs["186"][JobField::NodeList]);
         CHECK("/rstudio-test/slurm/home/slurmUser2/hostname-186.out" == jobs["186"][JobField::OutputFile]);
         CHECK("main" == jobs["186"][JobField::Partition]);
         CHECK("PartitionNodeLimit" == jobs["186"][JobField::Reason]);
         CHECK("Unknown" == jobs["186"][JobField::StartTime]);
         CHECK("PENDING" == jobs["186"][JobField::State]);
         CHECK("2019-02-05T23:03:14" == jobs["186"][JobField::SubmitTime]);
         CHECK("rstudio" == jobs["186"][JobField::Tags]);
         CHECK("slurmUser2" == jobs["186"][JobField::User]);
         CHECK("/rstudio-test/slurm/home/slurmUser2" == jobs["186"][JobField::WorkingDir]);
      }

      // Validate 187
      CHECK(jobs.find("187") != jobs.end());
      if (jobs.find("187") != jobs.end())
      {
         CHECK("" == jobs["187"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["187"][JobField::Command]);
         CHECK("2019-02-05T23:04:09" == jobs["187"][JobField::EligibleTime]);
         CHECK("Unknown" == jobs["187"][JobField::EndTime]);
         CHECK("/rstudio-test/slurm/home/slurmUser1/hostname-187.err" == jobs["187"][JobField::ErrorFile]);
         CHECK("" == jobs["187"][JobField::Exe]);
         CHECK("0:0" == jobs["187"][JobField::ExitCode]);
         CHECK("187" == jobs["187"][JobField::Id]);
         CHECK("" == jobs["187"][JobField::Input]);
         CHECK("2019-02-05T23:04:09" == jobs["187"][JobField::LastCheckTime]);
         CHECK("hostname" == jobs["187"][JobField::Name]);
         CHECK("(null)" == jobs["187"][JobField::NodeList]);
         CHECK("/rstudio-test/slurm/home/slurmUser1/hostname-187.out" == jobs["187"][JobField::OutputFile]);
         CHECK("main" == jobs["187"][JobField::Partition]);
         CHECK("PartitionNodeLimit" == jobs["187"][JobField::Reason]);
         CHECK("Unknown" == jobs["187"][JobField::StartTime]);
         CHECK("PENDING" == jobs["187"][JobField::State]);
         CHECK("2019-02-05T23:04:09" == jobs["187"][JobField::SubmitTime]);
         CHECK("rstudio,test,job" == jobs["187"][JobField::Tags]);
         CHECK("slurmUser1" == jobs["187"][JobField::User]);
         CHECK("/rstudio-test/slurm/home/slurmUser1" == jobs["187"][JobField::WorkingDir]);
      }

      // Validate 188
      CHECK(jobs.find("188") != jobs.end());
      if (jobs.find("188") != jobs.end())
      {
         CHECK("-E" == jobs["188"][JobField::Arguments]);
         CHECK("" == jobs["188"][JobField::Command]);
         CHECK("2019-02-05T23:50:10" == jobs["188"][JobField::EligibleTime]);
         CHECK("2019-02-05T23:50:11" == jobs["188"][JobField::EndTime]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/postman test-188.err" == jobs["188"][JobField::ErrorFile]);
         CHECK("cat" == jobs["188"][JobField::Exe]);
         CHECK("0:0" == jobs["188"][JobField::ExitCode]);
         CHECK("188" == jobs["188"][JobField::Id]);
         CHECK("Testing\nExe\nwith\nStdin" == jobs["188"][JobField::Input]);
         CHECK("2019-02-05T23:50:11" == jobs["188"][JobField::LastCheckTime]);
         CHECK("postman test" == jobs["188"][JobField::Name]);
         CHECK("node1" == jobs["188"][JobField::NodeList]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/postman test-188.out" == jobs["188"][JobField::OutputFile]);
         CHECK("main" == jobs["188"][JobField::Partition]);
         CHECK("None" == jobs["188"][JobField::Reason]);
         CHECK("2019-02-05T23:50:11" == jobs["188"][JobField::StartTime]);
         CHECK("COMPLETED" == jobs["188"][JobField::State]);
         CHECK("2019-02-05T23:50:10" == jobs["188"][JobField::SubmitTime]);
         CHECK("slurmUser3" == jobs["188"][JobField::User]);
         CHECK("test,submit" == jobs["188"][JobField::Tags]);
         CHECK("/rstudio-test/slurm/home/slurmUser3" == jobs["188"][JobField::WorkingDir]);
      }

      CHECK(jobsToSkip.size() == 1);
      CHECK(jobsToSkip.find("189") != jobsToSkip.end());
   }

   test_that("Can parse short Slurm Job Summary List")
   {
      const std::string slurmJobListStr =
         "JobId=185 JobName=eNo1xzEOgCAMAEAfZI0giA48pkIDJhYSW/+vi9vdLRfULtqQCRLn+GeSCngXiXC2CIqflETPVsbUmbFleCQ6Ox9ojhSC2Zxb7L7R7Gl3NhH6NYfhBZs4IBE= UserId=slurmUser3(6002)\n"
         "JobId=186 JobName=eNo1x0kOgCAMAEA/VIOs8cBjShEhEUgo/F8v3mYGP5A7z4b1AqrR/9k5A46bPZTmYeKnwXPF0mGxdyZJa4QViZzGGE4ZjFTKHTpaa4i2F4X9HRI= UserId=slurmUser2(6001)\n"
         "JobId=187 JobName=eNo1xzEOgCAMAEAfRI2CQBx4DFAVjEBCy/91cbvr9EBqxNWXA2JB92emBL5f5CBXB+w/deKBuQk+iMXdAgxyVp/S6MUsZ7Sbx7DLoKVSdt3QGB3j9AK/dSBl UserId=slurmUser1(6000)\n"
         "JobId=188 JobName=eNoVy8ENgzAMQNGeM0UHwIdCoOkhRyaABdzYoZZKirARjA+9fr2/6heWn9qM5W6sBnxwTGiA66QRepASx6tLmVx/sNvFPm4wkgKGl/g/lW7vWQw2jZnJI2N6UGp9pmfwdVfnpktNeAWicDsB7BgmOQ== UserId=slurmUser3(6002)\n"
         "JobId=189 JobName=notRstudioJob UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901612 Nice=0 Account=(null) QOS=(null) JobState=COMPLETED Reason=None Dependency=(null) Requeue=0 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:50:10 EligibleTime=2019-02-05T23:50:10 StartTime=2019-02-05T23:50:11 EndTime=2019-02-05T23:50:11 Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:50:11 Partition=main AllocNode:Sid=control:10143 ReqNodeList=(null) ExcNodeList=(null) NodeList=node1 BatchHost=node1 NumNodes=1 NumCPUs=2 NumTasks=1 CPUs/Task=2 ReqB:S:C:T=0:0:*:* TRES=cpu=2,mem=100M,node=1,billing=2 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=2 MinMemoryNode=100M MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=(null) WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/postman test-188.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/postman test-188.out Power=\n"
         "JobId=190 JobName=missingFields\n";

      JobList jobs;
      std::set<std::string> jobsToSkip = { "189" };
      Error error = parseSlurmJobSummaries(slurmJobListStr, &jobsToSkip, &jobs);
      REQUIRE(!error);

      // Only the first 4 jobs should show up.
      CHECK(4 == jobs.size());

      // Validate 185
      CHECK(jobs.find("185") != jobs.end());
      if (jobs.find("185") != jobs.end())
      {
         CHECK("" == jobs["185"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["185"][JobField::Command]);
         CHECK("" == jobs["185"][JobField::Exe]);
         CHECK("185" == jobs["185"][JobField::Id]);
         CHECK("" == jobs["185"][JobField::Input]);
         CHECK("hostname" == jobs["185"][JobField::Name]);
         CHECK("testing,command" == jobs["185"][JobField::Tags]);
         CHECK("slurmUser3(6002)" == jobs["185"][JobField::User]);
      }

      // Validate 186
      CHECK(jobs.find("186") != jobs.end());
      if (jobs.find("186") != jobs.end())
      {
         CHECK("" == jobs["186"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["186"][JobField::Command]);
         CHECK("" == jobs["186"][JobField::Exe]);
         CHECK("186" == jobs["186"][JobField::Id]);
         CHECK("" == jobs["186"][JobField::Input]);
         CHECK("hostname" == jobs["186"][JobField::Name]);
         CHECK("rstudio" == jobs["186"][JobField::Tags]);
         CHECK("slurmUser2(6001)" == jobs["186"][JobField::User]);
      }

      // Validate 187
      CHECK(jobs.find("187") != jobs.end());
      if (jobs.find("187") != jobs.end())
      {
         CHECK("" == jobs["187"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["187"][JobField::Command]);
         CHECK("" == jobs["187"][JobField::Exe]);
         CHECK("187" == jobs["187"][JobField::Id]);
         CHECK("" == jobs["187"][JobField::Input]);
         CHECK("hostname" == jobs["187"][JobField::Name]);
         CHECK("rstudio,test,job" == jobs["187"][JobField::Tags]);
         CHECK("slurmUser1(6000)" == jobs["187"][JobField::User]);
      }

      // Validate 188
      CHECK(jobs.find("188") != jobs.end());
      if (jobs.find("188") != jobs.end())
      {
         CHECK("-E" == jobs["188"][JobField::Arguments]);
         CHECK("" == jobs["188"][JobField::Command]);
         CHECK("cat" == jobs["188"][JobField::Exe]);
         CHECK("188" == jobs["188"][JobField::Id]);
         CHECK("Testing\nExe\nwith\nStdin" == jobs["188"][JobField::Input]);
         CHECK("postman test" == jobs["188"][JobField::Name]);
         CHECK("test,submit" == jobs["188"][JobField::Tags]);
         CHECK("slurmUser3(6002)" == jobs["188"][JobField::User]);
      }


      CHECK(jobsToSkip.size() == 1);
      CHECK(jobsToSkip.find("189") != jobsToSkip.end());
   }

   test_that("Can parse long Slurm Job Summary List")
   {
      const std::string slurmJobListStr =
         "185                 eNo1xzEOgCAMAEAfZI0giA48pkIDJhYSW/+vi9vdLRfULtqQCRLn+GeSCngXiXC2CIqflETPVsbUmbFleCQ6Ox9ojhSC2Zxb7L7R7Gl3NhH6NYfhBZs4IBE=                                                                                                                                                                                                                                                                                                                                                                                            slurmUser3          PENDING             PartitionNodeLimit                                2019-02-05T23:02:12 2019-02-05T23:02:12 2019-02-05T23:02:12 Unknown             Unknown             0         \n"
         "186                 eNo1x0kOgCAMAEA/VIOs8cBjShEhEUgo/F8v3mYGP5A7z4b1AqrR/9k5A46bPZTmYeKnwXPF0mGxdyZJa4QViZzGGE4ZjFTKHTpaa4i2F4X9HRI=                                                                                                                                                                                                                                                                                                                                                                                                    slurmUser2          PENDING             PartitionNodeLimit                                2019-02-05T23:03:14 2019-02-05T23:03:14 2019-02-05T23:03:14 Unknown             Unknown             0         \n"
         "187                 eNo1xzEOgCAMAEAfRI2CQBx4DFAVjEBCy/91cbvr9EBqxNWXA2JB92emBL5f5CBXB+w/deKBuQk+iMXdAgxyVp/S6MUsZ7Sbx7DLoKVSdt3QGB3j9AK/dSBl                                                                                                                                                                                                                                                                                                                                                                                            slurmUser1          PENDING             PartitionNodeLimit                                2019-02-05T23:04:09 2019-02-05T23:04:09 2019-02-05T23:04:09 Unknown             Unknown             0         \n"
         "188                 eNoVy8ENgzAMQNGeM0UHwIdCoOkhRyaABdzYoZZKirARjA+9fr2/6heWn9qM5W6sBnxwTGiA66QRepASx6tLmVx/sNvFPm4wkgKGl/g/lW7vWQw2jZnJI2N6UGp9pmfwdVfnpktNeAWicDsB7BgmOQ==                                                                                                                                                                                                                                                                                                                                                            slurmUser3          COMPLETED           None                                              2019-02-05T23:50:10 2019-02-05T23:50:10 2019-02-05T23:50:11 2019-02-05T23:50:11 2019-02-05T23:50:11 1         \n"
         "189                 notRstudioJob                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                       slurmUser3          COMPLETED           None                                              2019-02-05T23:50:10 2019-02-05T23:50:10 2019-02-05T23:50:11 2019-02-05T23:50:11 2019-02-05T23:50:11 2         \n"
         "190                 missingFields\n";

      JobList jobs;
      std::set<std::string> jobsToSkip = { "188", "189" };
      Error error = parseSlurmJobSummaries(slurmJobListStr, false, &jobsToSkip, &jobs);
      REQUIRE(!error);

      // Only the first 4 jobs should show up.
      CHECK(3 == jobs.size());

      // Validate 185
      CHECK(jobs.find("185") != jobs.end());
      if (jobs.find("185") != jobs.end())
      {
         CHECK("" == jobs["185"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["185"][JobField::Command]);
         CHECK("2019-02-05T23:02:12" == jobs["185"][JobField::EligibleTime]);
         CHECK("Unknown" == jobs["185"][JobField::EndTime]);
         CHECK("" == jobs["185"][JobField::Exe]);
         CHECK("185" == jobs["185"][JobField::Id]);
         CHECK("" == jobs["185"][JobField::Input]);
         CHECK("2019-02-05T23:02:12" == jobs["185"][JobField::LastCheckTime]);
         CHECK("hostname" == jobs["185"][JobField::Name]);
         CHECK("PartitionNodeLimit" == jobs["185"][JobField::Reason]);
         CHECK("Unknown" == jobs["185"][JobField::StartTime]);
         CHECK("PENDING" == jobs["185"][JobField::State]);
         CHECK("2019-02-05T23:02:12" == jobs["185"][JobField::SubmitTime]);
         CHECK("testing,command" == jobs["185"][JobField::Tags]);
         CHECK("slurmUser3" == jobs["185"][JobField::User]);
         CHECK("0" == jobs["185"][JobField::ExitCode]);
      }

      // Validate 186
      CHECK(jobs.find("186") != jobs.end());
      if (jobs.find("186") != jobs.end())
      {
         CHECK("" == jobs["186"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["186"][JobField::Command]);
         CHECK("2019-02-05T23:03:14" == jobs["186"][JobField::EligibleTime]);
         CHECK("Unknown" == jobs["186"][JobField::EndTime]);
         CHECK("" == jobs["186"][JobField::Exe]);
         CHECK("186" == jobs["186"][JobField::Id]);
         CHECK("" == jobs["186"][JobField::Input]);
         CHECK("2019-02-05T23:03:14" == jobs["186"][JobField::LastCheckTime]);
         CHECK("hostname" == jobs["186"][JobField::Name]);
         CHECK("PartitionNodeLimit" == jobs["186"][JobField::Reason]);
         CHECK("Unknown" == jobs["186"][JobField::StartTime]);
         CHECK("PENDING" == jobs["186"][JobField::State]);
         CHECK("2019-02-05T23:03:14" == jobs["186"][JobField::SubmitTime]);
         CHECK("slurmUser2" == jobs["186"][JobField::User]);
         CHECK("0" == jobs["186"][JobField::ExitCode]);
      }

      // Validate 187
      CHECK(jobs.find("187") != jobs.end());
      if (jobs.find("187") != jobs.end())
      {
         CHECK("" == jobs["187"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["187"][JobField::Command]);
         CHECK("2019-02-05T23:04:09" == jobs["187"][JobField::EligibleTime]);
         CHECK("Unknown" == jobs["187"][JobField::EndTime]);
         CHECK("" == jobs["187"][JobField::Exe]);
         CHECK("187" == jobs["187"][JobField::Id]);
         CHECK("" == jobs["187"][JobField::Input]);
         CHECK("2019-02-05T23:04:09" == jobs["187"][JobField::LastCheckTime]);
         CHECK("hostname" == jobs["187"][JobField::Name]);
         CHECK("PartitionNodeLimit" == jobs["187"][JobField::Reason]);
         CHECK("Unknown" == jobs["187"][JobField::StartTime]);
         CHECK("PENDING" == jobs["187"][JobField::State]);
         CHECK("2019-02-05T23:04:09" == jobs["187"][JobField::SubmitTime]);
         CHECK("rstudio,test,job" == jobs["187"][JobField::Tags]);
         CHECK("slurmUser1" == jobs["187"][JobField::User]);
         CHECK("0" == jobs["187"][JobField::ExitCode]);
      }

      // 188 should have been skipped.
      CHECK(jobs.find("188") == jobs.end());
      CHECK(jobsToSkip.size() == 2);
      CHECK(jobsToSkip.find("188") != jobsToSkip.end());
      CHECK(jobsToSkip.find("189") != jobsToSkip.end());
   }

   test_that("Can parse empty Slurm Job Lists")
   {
      JobList list;
      std::set<std::string> jobsToSkip;
      Error error = parseSlurmJobs("", &jobsToSkip, &list);
      REQUIRE(!error);
      CHECK(0 == list.size());
      CHECK(jobsToSkip.empty());

      list.clear();
      error = parseSlurmJobSummaries("", &jobsToSkip, &list);
      REQUIRE(!error);
      CHECK(0 == list.size());
      CHECK(jobsToSkip.empty());

   }

   test_that("Can update job info")
   {
      JobPtr job = boost::make_shared<Job>();
      job->id = "188";
      job->name = "postman test";
      job->exe = "cat";
      job->args = { "-E" };
      job->status = Job::Status::Pending;
      job->tags = { "test", "submit" };
      job->stdin = "Testing\nExe\nwith\nStdin";
      job->user = "slurmUser3(6002)";

      std::string jobStr = "JobId=188 JobName=eNoVy8ENgzAMQNGeM0UHwIdCoOkhRyaABdzYoZZKirARjA+9fr2/6heWn9qM5W6sBnxwTGiA66QRepASx6tLmVx/sNvFPm4wkgKGl/g/lW7vWQw2jZnJI2N6UGp9pmfwdVfnpktNeAWicDsB7BgmOQ== UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901612 Nice=0 Account=(null) QOS=(null) JobState=COMPLETED Reason=AllGood Dependency=(null) Requeue=0 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=1:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:50:10 EligibleTime=2019-02-05T23:50:10 StartTime=2019-02-05T23:50:11 EndTime=2019-02-05T23:50:11 Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:50:11 Partition=main AllocNode:Sid=control:10143 ReqNodeList=(null) ExcNodeList=(null) NodeList=node1 BatchHost=node1 NumNodes=1 NumCPUs=2 NumTasks=1 CPUs/Task=2 ReqB:S:C:T=0:0:*:* TRES=cpu=2,mem=100M,node=1,billing=2 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=2 MinMemoryNode=100M MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=(null) WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/postman test-188.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/postman test-188.out Power=";

      JobDesc jobDesc;
      std::set<std::string> jobsToSkip;
      Error error = parseSlurmJob(jobStr, &jobsToSkip, &jobDesc);
      REQUIRE(!error);

      SlurmTimeZonePtr slurmTz(new SlurmTimeZone(ioService));
      error = updateJobInfo(jobDesc, slurmTz, job);
      REQUIRE(!error);

      if (!error)
      {
         boost::posix_time::ptime submitTime = boost::date_time::parse_delimited_time<boost::posix_time::ptime>(
            "2019-02-05T23:50:10", 'T');
         boost::posix_time::ptime endTime = boost::date_time::parse_delimited_time<boost::posix_time::ptime>(
            "2019-02-05T23:50:11", 'T');
         CHECK(endTime == job->lastUpdateTime);
         CHECK(submitTime == job->submissionTime);
         CHECK(Job::Status::Finished == job->status);
         CHECK("Reason: AllGood" == job->statusMessage);
         CHECK("/rstudio-test/slurm/home/slurmUser3/postman test-188.out" == job->stdoutFile);
         CHECK("/rstudio-test/slurm/home/slurmUser3/postman test-188.err" == job->stderrFile);
         CHECK(1 == job->exitCode);
      }

      CHECK(jobsToSkip.empty());
   }

   test_that("Can convert command Launcher Job to Slurm Command")
   {
      JobPtr job = boost::make_shared<Job>();
      job->name = "launcher job";
      job->user = "slurmUser3";
      job->command = "cat";
      job->args = { "-E" };
      job->tags = { "rstudio" };
      job->stdin = "To be cat-ed.";

      SlurmCommand command;
      std::string fullName;
      Error error = jobToSlurmCommand(job, false, "", &fullName, &command);

      REQUIRE(!error);

      if (!error)
      {
         CHECK("sbatch" == command.command());

         std::vector<std::string> expectedArgs = {
            "--ntasks=1",
            "--parsable",
            "--no-requeue",
            "--quiet",
            "--job-name=" + fullName,
            "--output=launcher job-%j.out",
            "--error=launcher job-%j.err"};
         CHECK(expectedArgs.size() == command.args().size());
         for (std::string arg: command.args())
         {
            bool found = std::find(expectedArgs.begin(), expectedArgs.end(), arg) != expectedArgs.end();
            CHECK(found);
            if (!found)
               std::cout << "Actual arg: " << arg << std::endl;
         }

         CHECK("#!/bin/sh\nsrun cat -E <<SrunStdInEscape\nTo be cat-ed.\nSrunStdInEscape" == command.stdin());

         // Convert a simple job summary back to the orginal to validate correct job name generation.
         std::string summaryStr = "JobId=33 JobName=" + fullName + " UserId=slurmUser3";
         JobDesc summary;
         std::set<std::string> jobsToSkip;
         error = parseSlurmJobSummary(summaryStr, &jobsToSkip, &summary);
         REQUIRE(!error);

         if (!error)
         {
            CHECK(job->name == summary[JobField::Name]);
            CHECK(job->args[0] == summary[JobField::Arguments]);
            CHECK(job->command == summary[JobField::Command]);
            CHECK("" == summary[JobField::Exe]);
            CHECK(job->user == summary[JobField::User]);
            CHECK(job->stdin == summary[JobField::Input]);
            CHECK(job->tags[0] == summary[JobField::Tags]);
         }

         CHECK(jobsToSkip.empty());
      }
   }

   test_that("Can convert exe Launcher Job to Slurm Command")
   {
      JobPtr job = boost::make_shared<Job>();
      job->name = "some-job";
      job->user = "slurmUser3";
      job->exe = "cat";
      job->args = { "-E", "-F" };
      job->tags = { "rstudio", "dog" };

      SlurmCommand command;
      std::string fullName;
      Error error = jobToSlurmCommand(job, true, "", &fullName, &command);

      REQUIRE(!error);
      if (!error)
      {
         CHECK("sbatch" == command.command());

         std::vector<std::string> expectedArgs = {
            "--ntasks=1",
            "--parsable",
            "--no-requeue",
            "--quiet",
            "--job-name=" + fullName,
            "--uid=slurmUser3",
            "--output=some-job-%j.out",
            "--error=some-job-%j.err"};
         CHECK(expectedArgs.size() == command.args().size());
         for (std::string arg: command.args())
         {
            bool found = std::find(expectedArgs.begin(), expectedArgs.end(), arg) != expectedArgs.end();
            CHECK(found);
            if (!found)
               std::cout << "Actual arg: " << arg << std::endl;
         }

         CHECK("#!/bin/sh\nsrun cat -E -F" == command.stdin());

         // Convert a simple job summary back to the orginal to validate correct job name generation.
         std::string summaryStr = "JobId=33 JobName=" + fullName + " UserId=slurmUser3";
         JobDesc summary;;
         std::set<std::string> jobsToSkip;
         error = parseSlurmJobSummary(summaryStr, &jobsToSkip, &summary);
         REQUIRE(!error);

         if (!error)
         {
            CHECK(job->name == summary[JobField::Name]);
            CHECK(job->args[0] + "," + job->args[1] == summary[JobField::Arguments]);
            CHECK("" == summary[JobField::Command]);
            CHECK(job->exe == summary[JobField::Exe]);
            CHECK(job->user == summary[JobField::User]);
            CHECK("" == summary[JobField::Input]);
            CHECK(job->tags[0] + "," + job->tags[1] == summary[JobField::Tags]);
         }

         CHECK(jobsToSkip.empty());
      }
   }

   test_that("Can convert slurmJob to Job.")
   {
      std::string jobStr = "JobId=185 JobName=eNo1TMEOgyAU25n/4AaLMpx64GMeby+DTNDwMNvnD2fWQ9M2bQsvOqxcMyTS9CH3N1cOGsqTXSOJ6h1rkFJJiWtKoLYFYlY6ZsdrIhHztldxdMQSMwlfCF4sdIV20Ejib4/n+Aga8Ayb2Kgg5ap3dtZ0HnqP49hP1t7MPFE30GwNEgz3x3j5AsYFO0E= UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901615 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:02:12 EligibleTime=2019-02-05T23:02:12 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:02:13 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser3/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/hostname-185.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/hostname-185.out Power=";
      JobDesc jobDesc;
      ;
      std::set<std::string> jobsToSkip;
      Error error = parseSlurmJob(jobStr, &jobsToSkip, &jobDesc);
      REQUIRE(!error);

      SlurmTimeZonePtr slurmTz(new SlurmTimeZone(ioService));
      JobPtr pJob;
      error = slurmJobToJob(jobDesc, slurmTz, &pJob);
      REQUIRE(!error);

      if (!error)
      {
         boost::posix_time::ptime submitTime = boost::date_time::parse_delimited_time<boost::posix_time::ptime>(
            "2019-02-05T23:02:12", 'T');
         boost::posix_time::ptime lastTime = boost::date_time::parse_delimited_time<boost::posix_time::ptime>(
            "2019-02-05T23:02:13", 'T');
         std::vector<std::string> expectedQueue = {"main"};

         ResourceLimit cpuLimit(ResourceLimit::Type::CpuCount, "4");

         CHECK("185" == pJob->id);
         CHECK("hostname" == pJob->name);
         CHECK("slurmUser3" == pJob->user);
         CHECK(expectedQueue == pJob->queues);
         CHECK("/rstudio-test/slurm/home/slurmUser3" == pJob->workingDirectory);
         CHECK(!pJob->container);
         CHECK("" == pJob->host);
         CHECK(pJob->placementConstraints.empty());
         CHECK(pJob->exposedPorts.empty());
         CHECK(pJob->mounts.empty());
         CHECK(pJob->config.empty());

         CHECK(1 == pJob->resourceLimits.size());
         CHECK(cpuLimit.type == pJob->resourceLimits[0].type);
         CHECK(cpuLimit.value == pJob->resourceLimits[0].value);
         CHECK(cpuLimit.maxValue == pJob->resourceLimits[0].maxValue);
         CHECK(cpuLimit.defaultValue == pJob->resourceLimits[0].defaultValue);

         CHECK("Pending" == pJob->status);
         CHECK("Reason: PartitionNodeLimit" == pJob->statusMessage);
         CHECK(!pJob->pid);
         CHECK(!pJob->exitCode);
         CHECK("" == pJob->command);
         CHECK("hostname.sh" == pJob->exe);
         CHECK("some\ninput\nwith\nline\nbreaks\n" == pJob->stdin);
         CHECK(pJob->environment.empty());
         CHECK("/rstudio-test/slurm/home/slurmUser3/hostname-185.out" == pJob->stdoutFile);
         CHECK("/rstudio-test/slurm/home/slurmUser3/hostname-185.err" == pJob->stderrFile);
         CHECK(lastTime == pJob->lastUpdateTime);
         CHECK(submitTime == pJob->submissionTime);

         std::vector<std::string> expectedArgs = {"arg,", "with%", "%comma", "plain", ""};
         std::vector<std::string> expectedTags = {"tag,with,comma", "tag%%ccwith%,percent"};

         CHECK(expectedArgs.size() == pJob->args.size());
         for (std::string arg: pJob->args)
         {
            bool found = std::find(expectedArgs.begin(), expectedArgs.end(), arg) != expectedArgs.end();
            CHECK(found);
            if (!found)
               std::cout << "Actual arg: " << arg << std::endl;
         }

         CHECK(expectedTags.size() == pJob->tags.size());
         for (std::string tag: pJob->tags)
         {
            bool found = std::find(expectedTags.begin(), expectedTags.end(), tag) != expectedTags.end();
            CHECK(found);
            if (!found)
               std::cout << "Actual tag: " << tag << std::endl;
         }

         CHECK(jobsToSkip.empty());
      }
   }
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
