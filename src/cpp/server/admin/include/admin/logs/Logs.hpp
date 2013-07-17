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

namespace core {
   class Error;
}

namespace admin {
namespace logs {

class LogsDataTable : public DataTable<std::string>
{
public:
   LogsDataTable();

private:
   bool includeRow(const std::string& row, const std::string& term) const;
   core::json::Object rowAsJson(const std::string& row) const;
   static std::vector<Column> columns();
};

core::Error initialize();

} // namespace logs
} // namespace admin

#endif // ADMIN_LOGS_LOGS

