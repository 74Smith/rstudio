#include <server_core/PyVersionsScanner.hpp>

#include <core/system/Process.hpp>

namespace rstudio {
namespace core {

std::vector<py_util::PyVersion> PyVersionsScanner::getPyVersions(std::vector<py_util::PythonPath> pathsToSearch)
{
   const std::string binSuffix = "/bin/python";
   for (const auto& p : pathsToSearch)
   {

      LOG_DEBUG_MESSAGE("Python: checking " + p.path.getAbsolutePath());
      if (!p.path.exists())
      {
         LOG_DEBUG_MESSAGE(p.path.getAbsolutePath() + "does not exist");
         continue;
      }

      if(p.searchRecursively)
      {

      }

      detectPyVersion(p.path.getAbsolutePath() + binSuffix);
   }
   return cachedVersions_;
}

bool PyVersionsScanner::detectPyVersion(const std::string& pythonBinPath,
                                        bool shouldCache)
{
   py_util::PyVersion version;
   FilePath path(pythonBinPath);
   std::string error;
   return detectPyVersion(path,
                          &version,
                          &error,
                          shouldCache);
}

bool PyVersionsScanner::detectPyVersion(const core::FilePath& pythonBinPath,
                                        core::py_util::PyVersion* pVersion,
                                        std::string* pErrMsg,
                                        bool shouldCache)
{
   std::string pyVersion;
   system::ProcessResult result;
   std::string pyCommand = pythonBinPath.getAbsolutePath() + " --version";

   Error error = runCommand(pyCommand, system::ProcessOptions(), &result);
   if (error)
   {
      LOG_ERROR(error);
      *pErrMsg = "Error checking Python version (" + pyCommand +
                 "), " + error.getSummary();
      LOG_INFO_MESSAGE(*pErrMsg);
      return false;
   }

   // --version info prints to stdout in python >= 3.4
   std::string output = result.stdOut;
   boost::algorithm::trim(output);
   if (output.empty())
   {
      // --version info prints to stderr in python < 3.4
      output = result.stdErr;
      boost::algorithm::trim(output);
      if (output.empty())
      {
         *pErrMsg = pyCommand + ": did not return any stdout or stderr output. exitcode: " + std::to_string(result.exitStatus);
         LOG_INFO_MESSAGE(*pErrMsg);
         return false;
      }
   }

   py_util::PyVersionNumber pyNum;
   if (!pyNum.parse(output))
   {
      *pErrMsg = pyCommand + ": did not return expected version format: `Python X.Y.Z`. Returned: " + output;
      LOG_INFO_MESSAGE(*pErrMsg);
      return false;
   }

   *pVersion = py_util::PyVersion(pythonBinPath, pyNum);
   LOG_DEBUG_MESSAGE("Found " + pythonBinPath.getAbsolutePath() + ": pyNum");
   if (shouldCache)
      cachedVersions_.push_back(*pVersion);

   return true;
}

} // core
} // rstudio
