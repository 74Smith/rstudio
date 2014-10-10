/*
 * Utilization.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <monitor/metrics/Utilization.hpp>

#include <boost/algorithm/string/trim.hpp>
#include <boost/algorithm/string/split.hpp>

#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/SafeConvert.hpp>
#include <core/system/Process.hpp>
#include <core/system/Environment.hpp>

using namespace core;

namespace monitor {
namespace metrics {

SystemUtilization getSystemUtilization(const FilePath& sysUtilizationPath,
                                       const FilePath& monitorDataPath)
{
   // struct to return
   SystemUtilization util;

   // set PYTHONPATH
   FilePath metricsPath = sysUtilizationPath.parent();
   core::system::ProcessOptions options;
   core::system::Options environment;
   core::system::setenv(&environment,
                        "PYTHONPATH",
                        metricsPath.childPath("local-packages").absolutePath());
   FilePath eggPath = monitorDataPath.childPath("python-eggs");
   core::system::setenv(&environment,
                        "PYTHON_EGG_CACHE",
                        eggPath.absolutePath());
   options.environment = environment;

   // run it
   core::system::ProcessResult result;
   Error error = core::system::runProgram(
                        sysUtilizationPath.absolutePath(),
                        std::vector<std::string>(),
                        std::string(),
                        options,
                        &result);
   if (error)
   {
      LOG_ERROR(error);
   }
   else if (result.exitStatus != EXIT_SUCCESS)
   {
      LOG_ERROR_MESSAGE("Error running rserver-utilization script: " +
                        result.stdErr);
   }
   else
   {
      // parse the returned output
      std::string info = boost::algorithm::trim_copy(result.stdOut);
      std::vector<std::string> fields;
      boost::algorithm::split(fields,
                              info,
                              boost::algorithm::is_any_of(":"));
      if (fields.size() == 7)
      {
         using namespace core::safe_convert;
         util.cpuPercent = stringTo<double>(fields[0], 0);
         util.memoryPercent = stringTo<double>(fields[1], 0);
         util.totalMemory = stringTo<double>(fields[2], 0);
         util.activeSessions = stringTo<int>(fields[3], 0);
         util.loadAverage = stringTo<double>(fields[4], 0);
         util.numCpus = stringTo<int>(fields[5],0);
         util.swapPercent = stringTo<double>(fields[6], 0);
      }
      else
      {
         LOG_WARNING_MESSAGE("Non-matching rserver-utilization info: " + info);
      }
   }

   return util;
}



} // namespace metrics
} // namespace monitor

