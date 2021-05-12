/*
 * LoggingTests.cpp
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

#include <tests/TestThat.hpp>

#include <core/Log.hpp>
#include <core/LogOptions.hpp>

#include <core/FileSerializer.hpp>
#include <core/system/Environment.hpp>
#include <core/system/System.hpp>

#include <shared_core/FilePath.hpp>
#include <shared_core/json/Json.hpp>

namespace rstudio {
namespace core {
namespace unit_tests {

void clearLogEnvVars()
{
   core::system::setenv("RS_LOG_LEVEL", std::string());
   core::system::setenv("RS_LOGGER_TYPE", std::string());
   core::system::setenv("RS_LOG_MESSAGE_FORMAT", std::string());
   core::system::setenv("RS_LOG_DIR", std::string());
   core::system::setenv("RS_LOG_CONF_FILE", std::string());
}

test_context("Logging")
{
   test_that("Can find logging.conf from env var")
   {
      FilePath tmpConfPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".conf", tmpConfPath));

      std::string confFileContents =
            "[*]\n"
            "logger-type=file\n"
            "log-level=info\n"
            "log-dir=" + tmpConfPath.getParent().getAbsolutePath();

      REQUIRE_FALSE(core::writeStringToFile(tmpConfPath, confFileContents));

      clearLogEnvVars();
      core::system::setenv("RS_LOG_CONF_FILE", tmpConfPath.getAbsolutePath());

      std::string id = core::system::generateShortenedUuid();
      REQUIRE_FALSE(core::system::initializeStderrLog("logging-tests-" + id, log::LogLevel::WARN, true));

      LOG_DEBUG_MESSAGE("Debug message");
      LOG_INFO_MESSAGE("Info message");
      LOG_WARNING_MESSAGE("Warning message");
      LOG_ERROR_MESSAGE("Error message");

      FilePath logFile = tmpConfPath.getParent().completeChildPath("logging-tests-" + id + ".log");
      REQUIRE(logFile.exists());

      std::string logFileContents;
      REQUIRE_FALSE(core::readStringFromFile(logFile, &logFileContents));

      REQUIRE(logFileContents.find("Debug message") == std::string::npos);
      REQUIRE(logFileContents.find("Info message") != std::string::npos);
      REQUIRE(logFileContents.find("Warning message") != std::string::npos);
      REQUIRE(logFileContents.find("Error message") != std::string::npos);
   }

   test_that("Can override logging based on env vars and write valid json format")
   {
      FilePath tmpConfPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".conf", tmpConfPath));

      std::string confFileContents =
            "[*]\n"
            "logger-type=file\n"
            "log-level=info\n"
            "log-dir=" + tmpConfPath.getParent().getAbsolutePath();

      REQUIRE_FALSE(core::writeStringToFile(tmpConfPath, confFileContents));

      clearLogEnvVars();
      core::system::setenv("RS_LOG_CONF_FILE", tmpConfPath.getAbsolutePath());
      core::system::setenv("RS_LOG_LEVEL", "DEBUG");
      core::system::setenv("RS_LOG_MESSAGE_FORMAT", "JSON");
      core::system::setenv("RS_LOGGER_TYPE", "FILE");

      FilePath logDir;
      REQUIRE_FALSE(FilePath::tempFilePath(logDir));
      core::system::setenv("RS_LOG_DIR", logDir.getAbsolutePath());

      std::string id = core::system::generateShortenedUuid();
      REQUIRE_FALSE(core::system::initializeStderrLog("logging-tests-" + id, log::LogLevel::WARN, true));
      REQUIRE_FALSE(core::system::reinitLog());

      LOG_DEBUG_MESSAGE("Debug message");
      LOG_INFO_MESSAGE("Info message");
      LOG_WARNING_MESSAGE("Warning message");
      LOG_ERROR_MESSAGE("Error message");

      FilePath logFile = logDir.completeChildPath("logging-tests-" + id + ".log");
      REQUIRE(logFile.exists());

      std::vector<std::string> lines;
      REQUIRE_FALSE(core::readStringVectorFromFile(logFile, &lines));
      REQUIRE_FALSE(lines.empty());

      for (const std::string& line : lines)
      {
         json::Object obj;
         REQUIRE_FALSE(obj.parse(line));

         REQUIRE(obj.hasMember("time"));
         REQUIRE(obj.hasMember("service"));
         REQUIRE(obj.hasMember("level"));
         REQUIRE(obj.hasMember("message"));

         REQUIRE(obj["service"].getString() == "logging-tests-" + id);
         REQUIRE((obj["message"].getString() == "Debug message" ||
                  obj["message"].getString() == "Info message" ||
                  obj["message"].getString() == "Warning message" ||
                  obj["message"].getString() == "Error message"));
      }

      test_that("Can reload logging configuration")
      {
      }

      test_that("Can log to named loggers")
      {
      }
   }
}

} // namespace unit_tests
} // namespace core
} // namespace rstudio
