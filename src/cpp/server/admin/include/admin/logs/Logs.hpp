/*
 * Logs.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#ifndef ADMIN_LOGS_LOGS
#define ADMIN_LOGS_LOGS

#include <string>

#include <admin/AdminDataTable.hpp>

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace admin {
namespace logs {

const char * const kUserQueryParam = "user";
const char * const kLogFileNameQueryParam = "logFileName";

class LogsDataTable : public DataTable<std::string>
{
public:
   explicit LogsDataTable(const std::string& username = std::string(),
                          bool includeHeader = true,
                          const std::string& logFileName = std::string());

private:
   bool includeRow(const std::string& row, const std::string& term) const;
   core::json::Object rowAsJson(const std::string& row) const;
   std::string dataSourceQueryString() const;
   static std::vector<Column> columns();

private:
   std::string username_;
   std::string logFileName_;
};

core::Error initialize();

core::FilePath getLogFilePath(const std::string& logFileName);

void initLogFileVars(std::map<std::string,std::string>& vars, const std::string& logFileName);

} // namespace logs
} // namespace admin
} // namespace rstudio

#endif // ADMIN_LOGS_LOGS

