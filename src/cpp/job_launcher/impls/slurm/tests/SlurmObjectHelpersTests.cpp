/*
* SlurmObjectHelperTests.cpp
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
         "JobId=183 JobName=eNo1xzEOgCAMAEAfZI0giA48pkIDJhYSW/+vi9vdLRfULtqQCRLn+GeSCngXiXC2CIqflETPVsbUmbFleCQ6Ox9ojhSC2Zxb7L7R7Gl3NhH6NYfhBZs4IBE= UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901615 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:02:12 EligibleTime=2019-02-05T23:02:12 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:02:12 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser3/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/hostname-183.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/hostname-183.out Power=";

      JobDesc job;
      Error error = parseSlurmJob(slurmJobStr, &job);
      REQUIRE(!error);

      if (!error)
      {
         CHECK("" == job[JobField::Arguments]);
         CHECK("hostname.sh" == job[JobField::Command]);
         CHECK("2019-02-05T23:02:12" == job[JobField::EligibleTime]);
         CHECK("Unknown" == job[JobField::EndTime]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/hostname-183.err" == job[JobField::ErrorFile]);
         CHECK("" == job[JobField::Exe]);
         CHECK("0:0" == job[JobField::ExitCode]);
         CHECK("183" == job[JobField::Id]);
         CHECK("" == job[JobField::Input]);
         CHECK("2019-02-05T23:02:12" == job[JobField::LastCheckTime]);
         CHECK("hostname" == job[JobField::Name]);
         CHECK("" == job[JobField::NodeList]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/hostname-183.out" == job[JobField::OutputFile]);
         CHECK("main" == job[JobField::Partition]);
         CHECK("PartitionNodeLimit" == job[JobField::Reason]);
         CHECK("Unknown" == job[JobField::StartTime]);
         CHECK("PENDING" == job[JobField::State]);
         CHECK("2019-02-05T23:02:12" == job[JobField::SubmitTime]);
         CHECK("testing,command" == job[JobField::Tags]);
         CHECK("slurmUser3" == job[JobField::User]);
         CHECK("/rstudio-test/slurm/home/slurmUser3" == job[JobField::WorkingDir]);
      }
   }

   test_that("Skip non-RStudio Slurm Job")
   {
      const std::string slurmJobStr =
         "JobId=184 JobName=hostname UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901615 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:02:12 EligibleTime=2019-02-05T23:02:12 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:02:12 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser3/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/hostname-184.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/hostname-184.out Power=";

      JobDesc job;
      Error error = parseSlurmJob(slurmJobStr, &job);
      REQUIRE_FALSE(error);
      CHECK(job.empty());
   }

   test_that("Fail to parse invalid Slurm Job")
   {
      const std::string slurmJobStr = "JobId=185 JobName=eNo1xzEOgCAMAEAfZI0giA48pkIDJhYSW/+vi9vdLRfULtqQCRLn+GeSCngXiXC2CIqflETPVsbUmbFleCQ6Ox9ojhSC2Zxb7L7R7Gl3NhH6NYfhBZs4IBE= UserId=slurmUser3(6002)";

      JobDesc job;
      Error error = parseSlurmJob(slurmJobStr, &job);
      CHECK(error);
      CHECK(errc::InvalidResponse == error.getCode());
   }

   test_that("Don't crash on almost empty job name")
   {
      const std::string slurmJobStr = "JobId=186 JobName=e UserId=slurmUser3(6002)";

      JobDesc job;
      Error error = parseSlurmJob(slurmJobStr, &job);
      REQUIRE_FALSE(error);
      CHECK(job.empty());
   }

   test_that("Can parse short Slurm Job Summary")
   {
      const std::string slurmJobStr =
         "JobId=187 JobName=eNo1xzEOgCAMAEAfZI0giA48pkIDJhYSW/+vi9vdLRfULtqQCRLn+GeSCngXiXC2CIqflETPVsbUmbFleCQ6Ox9ojhSC2Zxb7L7R7Gl3NhH6NYfhBZs4IBE= UserId=slurmUser3(6002)";

      JobDesc job;
      Error error = parseSlurmJobSummary(slurmJobStr, &job);
      REQUIRE_FALSE(error);

      if (!error)
      {
         CHECK("" == job[JobField::Arguments]);
         CHECK("hostname.sh" == job[JobField::Command]);
         CHECK("" == job[JobField::Exe]);
         CHECK("187" == job[JobField::Id]);
         CHECK("" == job[JobField::Input]);
         CHECK("hostname" == job[JobField::Name]);
         CHECK("testing,command" == job[JobField::Tags]);
         CHECK("slurmUser3(6002)" == job[JobField::User]);
      }
   }

   test_that("Can parse long Slurm Job Summary")
   {
      const std::string slurmJobStr =
         "188                 eNo1xzEOgCAMAEAfZI0giA48pkIDJhYSW/+vi9vdLRfULtqQCRLn+GeSCngXiXC2CIqflETPVsbUmbFleCQ6Ox9ojhSC2Zxb7L7R7Gl3NhH6NYfhBZs4IBE=                                                                                                                                                                                                                                                                                                                                                                                            slurmUser3          PENDING             PartitionNodeLimit                                2019-02-05T23:02:12 2019-02-05T23:02:12 2019-02-05T23:02:12 Unknown             Unknown             0         (null)              /rstudio-test/slurm/home/slurmUser3/hostname-188.out                                                                                                                                                                                                                                                                                                                                                                                                                                                                ";

      JobDesc job;
      Error error = parseSlurmJobSummary(slurmJobStr, false, &job);
      REQUIRE_FALSE(error);

      if (!error)
      {
         CHECK("" == job[JobField::Arguments]);
         CHECK("hostname.sh" == job[JobField::Command]);
         CHECK("2019-02-05T23:02:12" == job[JobField::EligibleTime]);
         CHECK("Unknown" == job[JobField::EndTime]);
         CHECK("" == job[JobField::Exe]);
         CHECK("188" == job[JobField::Id]);
         CHECK("" == job[JobField::Input]);
         CHECK("2019-02-05T23:02:12" == job[JobField::LastCheckTime]);
         CHECK("hostname" == job[JobField::Name]);
         CHECK("" == job[JobField::NodeList]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/hostname-188.out" == job[JobField::OutputFile]);
         CHECK("PartitionNodeLimit" == job[JobField::Reason]);
         CHECK("Unknown" == job[JobField::StartTime]);
         CHECK("PENDING" == job[JobField::State]);
         CHECK("2019-02-05T23:02:12" == job[JobField::SubmitTime]);
         CHECK("testing,command" == job[JobField::Tags]);
         CHECK("slurmUser3" == job[JobField::User]);
         CHECK("0" == job[JobField::ExitCode]);
      }
   }

   test_that("Fail to parse non-RStudio Slurm Job Summary")
   {
      const std::string slurmJobStr = "JobId=21 JobName=hostname UserId=slurmUser3(6002)";

      JobDesc job;
      Error error = parseSlurmJobSummary(slurmJobStr, &job);
      REQUIRE_FALSE(error);
   }

   test_that("Fail to parse invalid Slurm Job Summary")
   {
      const std::string slurmJobStr =
         "JobId=189 JobName=eNo1xzEOgCAMAEAfZI0giA48pkIDJhYSW/+vi9vdLRfULtqQCRLn+GeSCngXiXC2CIqflETPVsbUmbFleCQ6Ox9ojhSC2Zxb7L7R7Gl3NhH6NYfhBZs4IBE= JobState=PENDING Reason=PartitionNodeLimit SubmitTime=2019-02-05T23:02:12";

      JobDesc job;
      Error error = parseSlurmJobSummary(slurmJobStr, &job);
      CHECK(error);
      CHECK(errc::InvalidResponse == error.getCode());
   }

   test_that("Can parse Slurm Job List")
   {
      const std::string slurmJobListStr =
         "JobId=190 JobName=eNo1xzEOgCAMAEAfZI0giA48pkIDJhYSW/+vi9vdLRfULtqQCRLn+GeSCngXiXC2CIqflETPVsbUmbFleCQ6Ox9ojhSC2Zxb7L7R7Gl3NhH6NYfhBZs4IBE= UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901615 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:02:12 EligibleTime=2019-02-05T23:02:12 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:02:12 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser3/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/hostname-190.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/hostname-190.out Power=\n"
         "JobId=191 JobName=eNo1x0kOgCAMAEA/VIOs8cBjShEhEUgo/F8v3mYGP5A7z4b1AqrR/9k5A46bPZTmYeKnwXPF0mGxdyZJa4QViZzGGE4ZjFTKHTpaa4i2F4X9HRI= UserId=slurmUser2(6001) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901614 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:03:14 EligibleTime=2019-02-05T23:03:14 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:03:14 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser2/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser2 StdErr=/rstudio-test/slurm/home/slurmUser2/hostname-191.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser2/hostname-191.out Power=\n"
         "JobId=192 JobName=eNo1xzEOgCAMAEAfRI2CQBx4DFAVjEBCy/91cbvr9EBqxNWXA2JB92emBL5f5CBXB+w/deKBuQk+iMXdAgxyVp/S6MUsZ7Sbx7DLoKVSdt3QGB3j9AK/dSBl UserId=slurmUser1(6000) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901613 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:04:09 EligibleTime=2019-02-05T23:04:09 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:04:09 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser1/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser1 StdErr=/rstudio-test/slurm/home/slurmUser1/hostname-192.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser1/hostname-192.out Power=\n"
         "JobId=193 JobName=[RStudio Launcher] postman test UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901612 Nice=0 Account=(null) QOS=(null) JobState=COMPLETED Reason=None Dependency=(null) Requeue=0 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:50:10 EligibleTime=2019-02-05T23:50:10 StartTime=2019-02-05T23:50:11 EndTime=2019-02-05T23:50:11 Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:50:11 Partition=main AllocNode:Sid=control:10143 ReqNodeList=(null) ExcNodeList=(null) NodeList=node1 BatchHost=node1 NumNodes=1 NumCPUs=2 NumTasks=1 CPUs/Task=2 ReqB:S:C:T=0:0:*:* TRES=cpu=2,mem=100M,node=1,billing=2 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=2 MinMemoryNode=100M MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=(null) WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/postman test-193.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/postman test-193.out Power=\n"
         "JobId=194 JobName=notRstudioJob UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901612 Nice=0 Account=(null) QOS=(null) JobState=COMPLETED Reason=None Dependency=(null) Requeue=0 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:50:10 EligibleTime=2019-02-05T23:50:10 StartTime=2019-02-05T23:50:11 EndTime=2019-02-05T23:50:11 Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:50:11 Partition=main AllocNode:Sid=control:10143 ReqNodeList=(null) ExcNodeList=(null) NodeList=node1 BatchHost=node1 NumNodes=1 NumCPUs=2 NumTasks=1 CPUs/Task=2 ReqB:S:C:T=0:0:*:* TRES=cpu=2,mem=100M,node=1,billing=2 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=2 MinMemoryNode=100M MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=(null) WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/postman test-194.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/postman test-194.out Power=\n"
         "JobId=195 JobName=missingFields\n";

      JobList jobs;
      Error error = parseSlurmJobs(slurmJobListStr, &jobs);
      REQUIRE(!error);

      // Only the first 4 jobs should show up.
      CHECK(4 == jobs.size());

      // Validate 190
      CHECK(jobs.find("190") != jobs.end());
      if (jobs.find("190") != jobs.end())
      {
         CHECK("" == jobs["190"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["190"][JobField::Command]);
         CHECK("2019-02-05T23:02:12" == jobs["190"][JobField::EligibleTime]);
         CHECK("Unknown" == jobs["190"][JobField::EndTime]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/hostname-190.err" == jobs["190"][JobField::ErrorFile]);
         CHECK("" == jobs["190"][JobField::Exe]);
         CHECK("0:0" == jobs["190"][JobField::ExitCode]);
         CHECK("190" == jobs["190"][JobField::Id]);
         CHECK("" == jobs["190"][JobField::Input]);
         CHECK("2019-02-05T23:02:12" == jobs["190"][JobField::LastCheckTime]);
         CHECK("hostname" == jobs["190"][JobField::Name]);
         CHECK("" == jobs["190"][JobField::NodeList]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/hostname-190.out" == jobs["190"][JobField::OutputFile]);
         CHECK("main" == jobs["190"][JobField::Partition]);
         CHECK("PartitionNodeLimit" == jobs["190"][JobField::Reason]);
         CHECK("Unknown" == jobs["190"][JobField::StartTime]);
         CHECK("PENDING" == jobs["190"][JobField::State]);
         CHECK("2019-02-05T23:02:12" == jobs["190"][JobField::SubmitTime]);
         CHECK("testing,command" == jobs["190"][JobField::Tags]);
         CHECK("slurmUser3" == jobs["190"][JobField::User]);
         CHECK("/rstudio-test/slurm/home/slurmUser3" == jobs["190"][JobField::WorkingDir]);
      }

      // Validate 191
      CHECK(jobs.find("191") != jobs.end());
      if (jobs.find("191") != jobs.end())
      {
         CHECK("" == jobs["191"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["191"][JobField::Command]);
         CHECK("2019-02-05T23:03:14" == jobs["191"][JobField::EligibleTime]);
         CHECK("Unknown" == jobs["191"][JobField::EndTime]);
         CHECK("/rstudio-test/slurm/home/slurmUser2/hostname-191.err" == jobs["191"][JobField::ErrorFile]);
         CHECK("" == jobs["191"][JobField::Exe]);
         CHECK("0:0" == jobs["191"][JobField::ExitCode]);
         CHECK("191" == jobs["191"][JobField::Id]);
         CHECK("" == jobs["191"][JobField::Input]);
         CHECK("2019-02-05T23:03:14" == jobs["191"][JobField::LastCheckTime]);
         CHECK("hostname" == jobs["191"][JobField::Name]);
         CHECK("" == jobs["191"][JobField::NodeList]);
         CHECK("/rstudio-test/slurm/home/slurmUser2/hostname-191.out" == jobs["191"][JobField::OutputFile]);
         CHECK("main" == jobs["191"][JobField::Partition]);
         CHECK("PartitionNodeLimit" == jobs["191"][JobField::Reason]);
         CHECK("Unknown" == jobs["191"][JobField::StartTime]);
         CHECK("PENDING" == jobs["191"][JobField::State]);
         CHECK("2019-02-05T23:03:14" == jobs["191"][JobField::SubmitTime]);
         CHECK("rstudio" == jobs["191"][JobField::Tags]);
         CHECK("slurmUser2" == jobs["191"][JobField::User]);
         CHECK("/rstudio-test/slurm/home/slurmUser2" == jobs["191"][JobField::WorkingDir]);
      }

      // Validate 192
      CHECK(jobs.find("192") != jobs.end());
      if (jobs.find("192") != jobs.end())
      {
         CHECK("" == jobs["192"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["192"][JobField::Command]);
         CHECK("2019-02-05T23:04:09" == jobs["192"][JobField::EligibleTime]);
         CHECK("Unknown" == jobs["192"][JobField::EndTime]);
         CHECK("/rstudio-test/slurm/home/slurmUser1/hostname-192.err" == jobs["192"][JobField::ErrorFile]);
         CHECK("" == jobs["192"][JobField::Exe]);
         CHECK("0:0" == jobs["192"][JobField::ExitCode]);
         CHECK("192" == jobs["192"][JobField::Id]);
         CHECK("" == jobs["192"][JobField::Input]);
         CHECK("2019-02-05T23:04:09" == jobs["192"][JobField::LastCheckTime]);
         CHECK("hostname" == jobs["192"][JobField::Name]);
         CHECK("" == jobs["192"][JobField::NodeList]);
         CHECK("/rstudio-test/slurm/home/slurmUser1/hostname-192.out" == jobs["192"][JobField::OutputFile]);
         CHECK("main" == jobs["192"][JobField::Partition]);
         CHECK("PartitionNodeLimit" == jobs["192"][JobField::Reason]);
         CHECK("Unknown" == jobs["192"][JobField::StartTime]);
         CHECK("PENDING" == jobs["192"][JobField::State]);
         CHECK("2019-02-05T23:04:09" == jobs["192"][JobField::SubmitTime]);
         CHECK("rstudio,test,job" == jobs["192"][JobField::Tags]);
         CHECK("slurmUser1" == jobs["192"][JobField::User]);
         CHECK("/rstudio-test/slurm/home/slurmUser1" == jobs["192"][JobField::WorkingDir]);
      }

      // Validate 193
      CHECK(jobs.find("193") != jobs.end());
      if (jobs.find("193") != jobs.end())
      {
         CHECK("" == jobs["193"][JobField::Arguments]);
         CHECK("" == jobs["193"][JobField::Command]);
         CHECK("2019-02-05T23:50:10" == jobs["193"][JobField::EligibleTime]);
         CHECK("2019-02-05T23:50:11" == jobs["193"][JobField::EndTime]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/postman test-193.err" == jobs["193"][JobField::ErrorFile]);
         CHECK("" == jobs["193"][JobField::Exe]);
         CHECK("0:0" == jobs["193"][JobField::ExitCode]);
         CHECK("193" == jobs["193"][JobField::Id]);
         CHECK("" == jobs["193"][JobField::Input]);
         CHECK("2019-02-05T23:50:11" == jobs["193"][JobField::LastCheckTime]);
         CHECK("postman test" == jobs["193"][JobField::Name]);
         CHECK("node1" == jobs["193"][JobField::NodeList]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/postman test-193.out" == jobs["193"][JobField::OutputFile]);
         CHECK("main" == jobs["193"][JobField::Partition]);
         CHECK("None" == jobs["193"][JobField::Reason]);
         CHECK("2019-02-05T23:50:11" == jobs["193"][JobField::StartTime]);
         CHECK("COMPLETED" == jobs["193"][JobField::State]);
         CHECK("2019-02-05T23:50:10" == jobs["193"][JobField::SubmitTime]);
         CHECK("slurmUser3" == jobs["193"][JobField::User]);
         CHECK("" == jobs["193"][JobField::Tags]);
         CHECK("/rstudio-test/slurm/home/slurmUser3" == jobs["193"][JobField::WorkingDir]);
      }
   }

   test_that("Can parse short Slurm Job Summary List")
   {
      const std::string slurmJobListStr =
         "JobId=195 JobName=eNo1xzEOgCAMAEAfZI0giA48pkIDJhYSW/+vi9vdLRfULtqQCRLn+GeSCngXiXC2CIqflETPVsbUmbFleCQ6Ox9ojhSC2Zxb7L7R7Gl3NhH6NYfhBZs4IBE= UserId=slurmUser3(6002)\n"
         "JobId=196 JobName=eNo1x0kOgCAMAEA/VIOs8cBjShEhEUgo/F8v3mYGP5A7z4b1AqrR/9k5A46bPZTmYeKnwXPF0mGxdyZJa4QViZzGGE4ZjFTKHTpaa4i2F4X9HRI= UserId=slurmUser2(6001)\n"
         "JobId=197 JobName=eNo1xzEOgCAMAEAfRI2CQBx4DFAVjEBCy/91cbvr9EBqxNWXA2JB92emBL5f5CBXB+w/deKBuQk+iMXdAgxyVp/S6MUsZ7Sbx7DLoKVSdt3QGB3j9AK/dSBl UserId=slurmUser1(6000)\n"
         "JobId=198 JobName=eNoVy8ENgzAMQNGeM0UHwIdCoOkhRyaABdzYoZZKirARjA+9fr2/6heWn9qM5W6sBnxwTGiA66QRepASx6tLmVx/sNvFPm4wkgKGl/g/lW7vWQw2jZnJI2N6UGp9pmfwdVfnpktNeAWicDsB7BgmOQ== UserId=slurmUser3(6002)\n"
         "JobId=199 JobName=notRstudioJob UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901612 Nice=0 Account=(null) QOS=(null) JobState=COMPLETED Reason=None Dependency=(null) Requeue=0 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:50:10 EligibleTime=2019-02-05T23:50:10 StartTime=2019-02-05T23:50:11 EndTime=2019-02-05T23:50:11 Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:50:11 Partition=main AllocNode:Sid=control:10143 ReqNodeList=(null) ExcNodeList=(null) NodeList=node1 BatchHost=node1 NumNodes=1 NumCPUs=2 NumTasks=1 CPUs/Task=2 ReqB:S:C:T=0:0:*:* TRES=cpu=2,mem=100M,node=1,billing=2 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=2 MinMemoryNode=100M MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=(null) WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/postman test-198.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/postman test-198.out Power=\n"
         "JobId=200 JobName=missingFields\n";

      JobList jobs;
      Error error = parseSlurmJobSummaries(slurmJobListStr, &jobs);
      REQUIRE(!error);

      // Only the first 4 jobs should show up.
      CHECK(4 == jobs.size());

      // Validate 195
      CHECK(jobs.find("195") != jobs.end());
      if (jobs.find("195") != jobs.end())
      {
         CHECK("" == jobs["195"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["195"][JobField::Command]);
         CHECK("" == jobs["195"][JobField::Exe]);
         CHECK("195" == jobs["195"][JobField::Id]);
         CHECK("" == jobs["195"][JobField::Input]);
         CHECK("hostname" == jobs["195"][JobField::Name]);
         CHECK("testing,command" == jobs["195"][JobField::Tags]);
         CHECK("slurmUser3(6002)" == jobs["195"][JobField::User]);
      }

      // Validate 196
      CHECK(jobs.find("196") != jobs.end());
      if (jobs.find("196") != jobs.end())
      {
         CHECK("" == jobs["196"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["196"][JobField::Command]);
         CHECK("" == jobs["196"][JobField::Exe]);
         CHECK("196" == jobs["196"][JobField::Id]);
         CHECK("" == jobs["196"][JobField::Input]);
         CHECK("hostname" == jobs["196"][JobField::Name]);
         CHECK("rstudio" == jobs["196"][JobField::Tags]);
         CHECK("slurmUser2(6001)" == jobs["196"][JobField::User]);
      }

      // Validate 187
      CHECK(jobs.find("197") != jobs.end());
      if (jobs.find("197") != jobs.end())
      {
         CHECK("" == jobs["197"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["197"][JobField::Command]);
         CHECK("" == jobs["197"][JobField::Exe]);
         CHECK("197" == jobs["197"][JobField::Id]);
         CHECK("" == jobs["197"][JobField::Input]);
         CHECK("hostname" == jobs["197"][JobField::Name]);
         CHECK("rstudio,test,job" == jobs["197"][JobField::Tags]);
         CHECK("slurmUser1(6000)" == jobs["197"][JobField::User]);
      }

      // Validate 198
      CHECK(jobs.find("198") != jobs.end());
      if (jobs.find("198") != jobs.end())
      {
         CHECK("-E" == jobs["198"][JobField::Arguments]);
         CHECK("" == jobs["198"][JobField::Command]);
         CHECK("cat" == jobs["198"][JobField::Exe]);
         CHECK("198" == jobs["198"][JobField::Id]);
         CHECK("Testing\nExe\nwith\nStdin" == jobs["198"][JobField::Input]);
         CHECK("postman test" == jobs["198"][JobField::Name]);
         CHECK("test,submit" == jobs["198"][JobField::Tags]);
         CHECK("slurmUser3(6002)" == jobs["198"][JobField::User]);
      }
   }

   test_that("Can parse long Slurm Job Summary List")
   {
      const std::string slurmJobListStr =
         "201                 eNo1xzEOgCAMAEAfZI0giA48pkIDJhYSW/+vi9vdLRfULtqQCRLn+GeSCngXiXC2CIqflETPVsbUmbFleCQ6Ox9ojhSC2Zxb7L7R7Gl3NhH6NYfhBZs4IBE=                                                                                                                                                                                                                                                                                                                                                                                            slurmUser3          PENDING             PartitionNodeLimit                                2019-02-05T23:02:12 2019-02-05T23:02:12 2019-02-05T23:02:12 Unknown             Unknown             0         (null)              /rstudio-test/slurm/home/slurmUser3/hostname-201.out                                                                                                                                                                                                                                                                                                                                                                                                                                                                \n"
         "202                 eNo1x0kOgCAMAEA/VIOs8cBjShEhEUgo/F8v3mYGP5A7z4b1AqrR/9k5A46bPZTmYeKnwXPF0mGxdyZJa4QViZzGGE4ZjFTKHTpaa4i2F4X9HRI=                                                                                                                                                                                                                                                                                                                                                                                                    slurmUser2          PENDING             PartitionNodeLimit                                2019-02-05T23:03:14 2019-02-05T23:03:14 2019-02-05T23:03:14 Unknown             Unknown             0         (null)              /rstudio-test/slurm/home/slurmUser3/hostname-202.out                                                                                                                                                                                                                                                                                                                                                                                                                                                                \n"
         "203                 eNo1xzEOgCAMAEAfRI2CQBx4DFAVjEBCy/91cbvr9EBqxNWXA2JB92emBL5f5CBXB+w/deKBuQk+iMXdAgxyVp/S6MUsZ7Sbx7DLoKVSdt3QGB3j9AK/dSBl                                                                                                                                                                                                                                                                                                                                                                                            slurmUser1          PENDING             PartitionNodeLimit                                2019-02-05T23:04:09 2019-02-05T23:04:09 2019-02-05T23:04:09 Unknown             Unknown             0         (null)              /rstudio-test/slurm/home/slurmUser3/hostname-203.out                                                                                                                                                                                                                                                                                                                                                                                                                                                                \n"
         "204                 eNoVy8ENgzAMQNGeM0UHwIdCoOkhRyaABdzYoZZKirARjA+9fr2/6heWn9qM5W6sBnxwTGiA66QRepASx6tLmVx/sNvFPm4wkgKGl/g/lW7vWQw2jZnJI2N6UGp9pmfwdVfnpktNeAWicDsB7BgmOQ==                                                                                                                                                                                                                                                                                                                                                            slurmUser3          COMPLETED           None                                              2019-02-05T23:50:10 2019-02-05T23:50:10 2019-02-05T23:50:11 2019-02-05T23:50:11 2019-02-05T23:50:11 1         compute0            /rstudio-test/slurm/home/slurmUser3/postman test-204.out                                                                                                                                                                                                                                                                                                                                                                                                                                                            \n"
         "205                 notRstudioJob                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                       slurmUser3          COMPLETED           None                                              2019-02-05T23:50:10 2019-02-05T23:50:10 2019-02-05T23:50:11 2019-02-05T23:50:11 2019-02-05T23:50:11 2         (null)              /rstudio-test/slurm/home/slurmUser3/slurm-205.out                                                                                                                                                                                                                                                                                                                                                                                                                                                                   \n"
         "206                 missingFields\n";

      JobList jobs;
      Error error = parseSlurmJobSummaries(slurmJobListStr, false, &jobs);
      REQUIRE(!error);

      // Only the first 4 jobs should show up.
      CHECK(4 == jobs.size());

      // Validate 201
      CHECK(jobs.find("201") != jobs.end());
      if (jobs.find("201") != jobs.end())
      {
         CHECK("" == jobs["201"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["201"][JobField::Command]);
         CHECK("2019-02-05T23:02:12" == jobs["201"][JobField::EligibleTime]);
         CHECK("Unknown" == jobs["201"][JobField::EndTime]);
         CHECK("" == jobs["201"][JobField::Exe]);
         CHECK("201" == jobs["201"][JobField::Id]);
         CHECK("" == jobs["201"][JobField::Input]);
         CHECK("2019-02-05T23:02:12" == jobs["201"][JobField::LastCheckTime]);
         CHECK("hostname" == jobs["201"][JobField::Name]);
         CHECK("" == jobs["201"][JobField::NodeList]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/hostname-201.out" == jobs["201"][JobField::OutputFile]);
         CHECK("PartitionNodeLimit" == jobs["201"][JobField::Reason]);
         CHECK("Unknown" == jobs["201"][JobField::StartTime]);
         CHECK("PENDING" == jobs["201"][JobField::State]);
         CHECK("2019-02-05T23:02:12" == jobs["201"][JobField::SubmitTime]);
         CHECK("testing,command" == jobs["201"][JobField::Tags]);
         CHECK("slurmUser3" == jobs["201"][JobField::User]);
         CHECK("0" == jobs["201"][JobField::ExitCode]);
      }

      // Validate 202
      CHECK(jobs.find("202") != jobs.end());
      if (jobs.find("202") != jobs.end())
      {
         CHECK("" == jobs["202"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["202"][JobField::Command]);
         CHECK("2019-02-05T23:03:14" == jobs["202"][JobField::EligibleTime]);
         CHECK("Unknown" == jobs["202"][JobField::EndTime]);
         CHECK("" == jobs["202"][JobField::Exe]);
         CHECK("202" == jobs["202"][JobField::Id]);
         CHECK("" == jobs["202"][JobField::Input]);
         CHECK("2019-02-05T23:03:14" == jobs["202"][JobField::LastCheckTime]);
         CHECK("hostname" == jobs["202"][JobField::Name]);
         CHECK("" == jobs["202"][JobField::NodeList]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/hostname-202.out" == jobs["202"][JobField::OutputFile]);
         CHECK("PartitionNodeLimit" == jobs["202"][JobField::Reason]);
         CHECK("Unknown" == jobs["202"][JobField::StartTime]);
         CHECK("PENDING" == jobs["202"][JobField::State]);
         CHECK("2019-02-05T23:03:14" == jobs["202"][JobField::SubmitTime]);
         CHECK("slurmUser2" == jobs["202"][JobField::User]);
         CHECK("0" == jobs["202"][JobField::ExitCode]);
      }

      // Validate 203
      CHECK(jobs.find("203") != jobs.end());
      if (jobs.find("203") != jobs.end())
      {
         CHECK("" == jobs["203"][JobField::Arguments]);
         CHECK("hostname.sh" == jobs["203"][JobField::Command]);
         CHECK("2019-02-05T23:04:09" == jobs["203"][JobField::EligibleTime]);
         CHECK("Unknown" == jobs["203"][JobField::EndTime]);
         CHECK("" == jobs["203"][JobField::Exe]);
         CHECK("203" == jobs["203"][JobField::Id]);
         CHECK("" == jobs["203"][JobField::Input]);
         CHECK("2019-02-05T23:04:09" == jobs["203"][JobField::LastCheckTime]);
         CHECK("hostname" == jobs["203"][JobField::Name]);
         CHECK("" == jobs["203"][JobField::NodeList]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/hostname-203.out" == jobs["203"][JobField::OutputFile]);
         CHECK("PartitionNodeLimit" == jobs["203"][JobField::Reason]);
         CHECK("Unknown" == jobs["203"][JobField::StartTime]);
         CHECK("PENDING" == jobs["203"][JobField::State]);
         CHECK("2019-02-05T23:04:09" == jobs["203"][JobField::SubmitTime]);
         CHECK("rstudio,test,job" == jobs["203"][JobField::Tags]);
         CHECK("slurmUser1" == jobs["203"][JobField::User]);
         CHECK("0" == jobs["203"][JobField::ExitCode]);
      }

      // Validate 204
      CHECK(jobs.find("204") != jobs.end());
      if (jobs.find("204") != jobs.end())
      {
         CHECK("-E" == jobs["204"][JobField::Arguments]);
         CHECK("" == jobs["204"][JobField::Command]);
         CHECK("2019-02-05T23:50:10" == jobs["204"][JobField::EligibleTime]);
         CHECK("2019-02-05T23:50:11" == jobs["204"][JobField::EndTime]);
         CHECK("cat" == jobs["204"][JobField::Exe]);
         CHECK("204" == jobs["204"][JobField::Id]);
         CHECK("Testing\nExe\nwith\nStdin" == jobs["204"][JobField::Input]);
         CHECK("2019-02-05T23:50:11" == jobs["204"][JobField::LastCheckTime]);
         CHECK("postman test" == jobs["204"][JobField::Name]);
         CHECK("compute0" == jobs["204"][JobField::NodeList]);
         CHECK("/rstudio-test/slurm/home/slurmUser3/postman test-204.out" == jobs["204"][JobField::OutputFile]);
         CHECK("None" == jobs["204"][JobField::Reason]);
         CHECK("2019-02-05T23:50:11" == jobs["204"][JobField::StartTime]);
         CHECK("COMPLETED" == jobs["204"][JobField::State]);
         CHECK("2019-02-05T23:50:10" == jobs["204"][JobField::SubmitTime]);
         CHECK("test,submit" == jobs["204"][JobField::Tags]);
         CHECK("1" == jobs["204"][JobField::ExitCode]);
      }
   }

   test_that("Can parse empty Slurm Job Lists")
   {
      JobList list;
      Error error = parseSlurmJobs("", &list);
      REQUIRE(!error);
      CHECK(0 == list.size());

      list.clear();
      error = parseSlurmJobSummaries("", &list);
      REQUIRE(!error);
      CHECK(0 == list.size());

   }

   test_that("Can update job info")
   {
      JobPtr job = boost::make_shared<Job>();
      job->id = "206";
      job->name = "postman test";
      job->exe = "cat";
      job->args = { "-E" };
      job->status = Job::Status::Pending;
      job->tags = { "test", "submit" };
      job->stdin = "Testing\nExe\nwith\nStdin";
      job->user = "slurmUser3(6002)";

      std::string jobStr = "JobId=206 JobName=eNoVy8ENgzAMQNGeM0UHwIdCoOkhRyaABdzYoZZKirARjA+9fr2/6heWn9qM5W6sBnxwTGiA66QRepASx6tLmVx/sNvFPm4wkgKGl/g/lW7vWQw2jZnJI2N6UGp9pmfwdVfnpktNeAWicDsB7BgmOQ== UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901612 Nice=0 Account=(null) QOS=(null) JobState=COMPLETED Reason=AllGood Dependency=(null) Requeue=0 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=1:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:50:10 EligibleTime=2019-02-05T23:50:10 StartTime=2019-02-05T23:50:11 EndTime=2019-02-05T23:50:11 Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:50:11 Partition=main AllocNode:Sid=control:10143 ReqNodeList=(null) ExcNodeList=(null) NodeList=node1 BatchHost=node1 NumNodes=1 NumCPUs=2 NumTasks=1 CPUs/Task=2 ReqB:S:C:T=0:0:*:* TRES=cpu=2,mem=100M,node=1,billing=2 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=2 MinMemoryNode=100M MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=(null) WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/postman test-206.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/postman test-206.out Power=";

      JobDesc jobDesc;
      Error error = parseSlurmJob(jobStr, &jobDesc);
      REQUIRE(!error);
      REQUIRE(!jobDesc[JobField::Name].empty());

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
         CHECK("/rstudio-test/slurm/home/slurmUser3/postman test-206.out" == job->stdoutFile);
         CHECK("/rstudio-test/slurm/home/slurmUser3/postman test-206.err" == job->stderrFile);
         CHECK(1 == job->exitCode);
      }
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

         std::string cwd = FilePath::safeCurrentPath(FilePath(".")).getAbsolutePath();

         std::vector<std::string> expectedArgs = {
            "--nodes=1",
            "--ntasks=1",
            "--parsable",
            "--no-requeue",
            "--job-name=[RStudio Launcher] " + fullName,
            "--output=" + cwd + "/launcher job-%j.out",
            "--error="+ cwd + "/launcher job-%j.err"};
         CHECK(expectedArgs.size() == command.args().size());
         for (std::string arg: command.args())
         {
            bool found = std::find(expectedArgs.begin(), expectedArgs.end(), arg) != expectedArgs.end();
            CHECK(found);
            if (!found)
               std::cout << "Actual arg: " << arg << std::endl;
         }

         CHECK("#!/bin/bash\n'echo' '-E' 'YXJncz0tRTtjbWQ9Y2F0O3N0ZGluPVRvIGJlIGNhdC1lZC47dGFncz1yc3R1ZGlvOw=='\n'cat' '-E' <<\"SrunStdInEscape\"\nTo be cat-ed.\nSrunStdInEscape\n'/bin/sh' '-c' '(echo && echo a517ba9a76e048d9907316b37bad4c1a) | tee /dev/stderr'" == command.stdin());

         // Convert a simple job summary back to the orginal to validate correct job name generation.
         std::string summaryStr = "JobId=33 JobName=[RStudio Launcher] " + fullName + " UserId=slurmUser3";
         JobDesc summary;
         error = parseSlurmJobSummary(summaryStr, &summary);
         REQUIRE(!error);

         if (!error)
         {
            CHECK("33" == summary[JobField::Id]);
            CHECK(job->name == summary[JobField::Name]);
            CHECK("" == summary[JobField::Arguments]);
            CHECK("" == summary[JobField::Command]);
            CHECK("" == summary[JobField::Exe]);
            CHECK(job->user == summary[JobField::User]);
            CHECK("" == summary[JobField::Input]);
            CHECK("" == summary[JobField::Tags]);
         }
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

         std::string cwd = FilePath::safeCurrentPath(FilePath(".")).getAbsolutePath();

         std::vector<std::string> expectedArgs = {
            "--nodes=1",
            "--ntasks=1",
            "--parsable",
            "--no-requeue",
            "--job-name=[RStudio Launcher] " + fullName,
            "--uid=slurmUser3",
            "--output=" + cwd + "/some-job-%j.out",
            "--error=" + cwd + "/some-job-%j.err"};
         CHECK(expectedArgs.size() == command.args().size());
         for (std::string arg: command.args())
         {
            bool found = std::find(expectedArgs.begin(), expectedArgs.end(), arg) != expectedArgs.end();
            CHECK(found);
            if (!found)
               std::cout << "Actual arg: " << arg << std::endl;
         }

         CHECK("#!/bin/bash\n'echo' '-E' 'YXJncz0tRSwtRjtleGU9Y2F0O3RhZ3M9cnN0dWRpbyxkb2c7'\n'cat' '-E' '-F'\n'/bin/sh' '-c' '(echo && echo a517ba9a76e048d9907316b37bad4c1a) | tee /dev/stderr'" == command.stdin());

         // Convert a simple job summary back to the orginal to validate correct job name generation.
         std::string summaryStr = "JobId=33 JobName=[RStudio Launcher] " + fullName + " UserId=slurmUser3";
         JobDesc summary;
         error = parseSlurmJobSummary(summaryStr, &summary);
         REQUIRE(!error);

         if (!error)
         {
            CHECK(job->name == summary[JobField::Name]);
            CHECK("" == summary[JobField::Arguments]);
            CHECK("" == summary[JobField::Command]);
            CHECK("" == summary[JobField::Exe]);
            CHECK(job->user == summary[JobField::User]);
            CHECK("" == summary[JobField::Input]);
            CHECK("" == summary[JobField::Tags]);
         }
      }
   }

   test_that("Can convert slurmJob to Job.")
   {
      std::string jobStr = "JobId=207 JobName=eNo1TMEOgyAU25n/4AaLMpx64GMeby+DTNDwMNvnD2fWQ9M2bQsvOqxcMyTS9CH3N1cOGsqTXSOJ6h1rkFJJiWtKoLYFYlY6ZsdrIhHztldxdMQSMwlfCF4sdIV20Ejib4/n+Aga8Ayb2Kgg5ap3dtZ0HnqP49hP1t7MPFE30GwNEgz3x3j5AsYFO0E= UserId=slurmUser3(6002) GroupId=slurmusers(6000) MCS_label=N/A Priority=4294901615 Nice=0 Account=(null) QOS=(null) JobState=PENDING Reason=PartitionNodeLimit Dependency=(null) Requeue=1 Restarts=0 BatchFlag=1 Reboot=0 ExitCode=0:0 RunTime=00:00:00 TimeLimit=UNLIMITED TimeMin=N/A SubmitTime=2019-02-05T23:02:12 EligibleTime=2019-02-05T23:02:12 StartTime=Unknown EndTime=Unknown Deadline=N/A PreemptTime=None SuspendTime=None SecsPreSuspend=0 LastSchedEval=2019-02-05T23:02:13 Partition=main AllocNode:Sid=control:9695 ReqNodeList=(null) ExcNodeList=(null) NodeList=(null) NumNodes=4-4 NumCPUs=4 NumTasks=4 CPUs/Task=1 ReqB:S:C:T=0:0:*:* TRES=cpu=4,node=4 Socks/Node=* NtasksPerN:B:S:C=0:0:*:* CoreSpec=* MinCPUsNode=1 MinMemoryNode=0 MinTmpDiskNode=0 Features=(null) DelayBoot=00:00:00 Gres=(null) Reservation=(null) OverSubscribe=OK Contiguous=0 Licenses=(null) Network=(null) Command=/rstudio-test/slurm/home/slurmUser3/hostname.sh WorkDir=/rstudio-test/slurm/home/slurmUser3 StdErr=/rstudio-test/slurm/home/slurmUser3/hostname-207.err StdIn=/dev/null StdOut=/rstudio-test/slurm/home/slurmUser3/hostname-207.out Power=";
      JobDesc jobDesc;
      Error error = parseSlurmJob(jobStr, &jobDesc);
      REQUIRE(!error);
      REQUIRE(!jobDesc[JobField::Name].empty());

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

         CHECK("207" == pJob->id);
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
         CHECK("/rstudio-test/slurm/home/slurmUser3/hostname-207.out" == pJob->stdoutFile);
         CHECK("/rstudio-test/slurm/home/slurmUser3/hostname-207.err" == pJob->stderrFile);
         CHECK(lastTime == pJob->lastUpdateTime);
         CHECK(submitTime == pJob->submissionTime);

         std::vector<std::string> expectedArgs = {"arg,", "with%", "%comma", "plain"};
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
      }
   }
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
