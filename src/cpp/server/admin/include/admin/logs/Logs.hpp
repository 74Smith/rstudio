/*
 * Logs.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

class LogsDataTable : public DataTable<std::string>
{
public:
   explicit LogsDataTable(const std::string& username = std::string(),
                          bool includeHeader = true);

private:
   bool includeRow(const std::string& row, const std::string& term) const;
   core::json::Object rowAsJson(const std::string& row) const;
   std::string dataSourceQueryString() const;
   static std::vector<Column> columns();

private:
   std::string username_;
};

core::Error initialize();

} // namespace logs
} // namespace admin
} // namespace rstudio

#endif // ADMIN_LOGS_LOGS

