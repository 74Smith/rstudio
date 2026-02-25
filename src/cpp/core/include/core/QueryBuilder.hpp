/*
 * QueryBuilder.hpp
 *
 * Copyright (C) 2026 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef CORE_QUERYBUILDER_HPP
#define CORE_QUERYBUILDER_HPP

#include <core/Database.hpp>

#include <shared_core/json/Json.hpp>

#include <functional>
#include <memory>
#include <sstream>

namespace rstudio {
namespace core {
namespace database {

namespace detail {

// Polymorphic base type for bound values
struct QBBaseNode
{
   QBBaseNode(const std::string& column) : column(column) {}
   virtual ~QBBaseNode() {}

   virtual void apply(Query& query, const std::string& prefix = std::string()) = 0;

   std::string column;
};

// Typesafe container for bound values
template <typename T>
struct QBNode : public QBBaseNode
{
   QBNode(const std::string& column, T value) : QBBaseNode(column), value(value), isNull(false) {}
   QBNode(const std::string& column, std::nullptr_t) : QBBaseNode(column), value(), isNull(true) {}

   virtual ~QBNode() {}

   T value;
   bool isNull;

   void apply(Query& query, const std::string& prefix = std::string()) {
      query.withInputOrNull(value, isNull, prefix + column);
   }
};

// std::identity is C++20, so provide the one case we need here
std::string identity(const std::string& s) { return s; }

template <typename T, typename TO_STRING>
std::string commaJoin(const std::vector<T>& items, TO_STRING to_string)
{
   std::ostringstream ss;
   bool first = true;
   for (auto item : items)
   {
      if (first)
         first = false;
      else
         ss << ", ";
      ss << to_string(item);
   }
   return ss.str();
}

template <typename T, typename U>
boost::optional<T> optional_cast(const boost::optional<U>& v)
{
   if (v.has_value()) {
      return *v;
   }
   return boost::optional<T>(boost::none);
}

/**
 * Base class for query builder objects.
 *
 * Template parameter:
 *   CRTP: "Curiously Recurring Template Pattern"
 *         Subclasses should specify themselves as the template parameter.
 *         This permits the chainable functions to return the derived type.
 */
template <typename CRTP>
class QueryBuilder
{
public:
   QueryBuilder(DatabaseConnection db, const std::string& table)
   : db(db), table(table)
   {
      // initializers only
   }

   virtual ~QueryBuilder()
   {
      for (auto node : nodes)
      {
         delete node;
      }
   }

   // Bind a known value to a named column
   template <typename T>
   CRTP& add(const std::string& column, const T& value)
   {
      nodes.push_back(new QBNode<T>(column, value));
      return *static_cast<CRTP*>(this);
   }

   // Bind an optional value ot a named column; store NULL if not set
   template <typename T>
   CRTP& add(const std::string& column, const boost::optional<T>& value)
   {
      if (value.has_value())
         nodes.push_back(new QBNode<T>(column, *value));
      else
         nodes.push_back(new QBNode<T>(column, nullptr));
      return *static_cast<CRTP*>(this);
   }

   // Convert JSON to string to store in a named column
   CRTP& add(const std::string& column, const json::Value& value)
   {
      nodes.push_back(new QBNode<std::string>(column, value.write()));
      return *static_cast<CRTP*>(this);
   }

   // Convert optional JSON to string to store in a named column; store NULL if not set
   CRTP& add(const std::string& column, const boost::optional<json::Value>& value)
   {
      if (!value.has_value())
         nodes.push_back(new QBNode<std::string>(column, nullptr));
      else
         nodes.push_back(new QBNode<std::string>(column, value->write()));
      return *static_cast<CRTP*>(this);
   }

   // Convert optional JSON to string to store in a named column; store NULL if not set
   CRTP& add(const std::string& column, const boost::optional<json::Array>& value)
   {
      return add(column, optional_cast<json::Value>(value));
   }

   // Convert optional JSON to string to store in a named column; store NULL if not set
   CRTP& add(const std::string& column, const boost::optional<json::Object>& value)
   {
      return add(column, optional_cast<json::Value>(value));
   }

   // Bind an optional value at a named column, but only if it's set (does not convert to NULL)
   template <typename T>
   CRTP& addIfSet(const std::string& column, const boost::optional<T>& value)
   {
      if (value.has_value())
         return add(column, value);
      return *static_cast<CRTP*>(this);
   }

   // Returns true if no columns have been bound
   bool empty() const
   {
      return nodes.empty();
   }

protected:
   std::string buildInsertQuery() const
   {
      std::ostringstream ss;
      ss << "INSERT INTO " << table << " (" << commaJoin(nodes, [](QBBaseNode* n){ return n->column; })
         << ") VALUES (" << commaJoin(nodes, [](QBBaseNode* n){ return ":" + n->column; }) << ")";
      return ss.str();
   }

   std::string buildSetClause(const std::vector<std::string>& exclude = {}) const
   {
      std::ostringstream ss;
      ss << " SET ";
      bool first = true;
      for (auto node : nodes)
      {
         if (std::find(exclude.begin(), exclude.end(), node->column) != exclude.end())
            continue;
         if (first)
            first = false;
         else
            ss << ", ";
         ss << node->column << " = :" << node->column;
      }
      return ss.str();
   }

   static void bindAll(Query& query, const std::vector<QBBaseNode*>& nodes, const std::string& prefix = std::string())
   {
      for (auto node : nodes)
      {
         node->apply(query, prefix);
      }
   }

   DatabaseConnection db;
   std::string table;
   std::vector<QBBaseNode*> nodes;
};

}

/**
 * Object to construct an `INSERT INTO` query.
 *
 * Example usage:
 *    InsertBuilder builder(dbConnection, "table_name");
 *    builder.add("column_a", value)
 *           .add("column_b", value);
 *    Query query = builder.build();
 *
 * NOTE: Don't write `Query query = InsertBuilder(...)....build()` because
 * the bound values will be deleted before SOCI can execute the query.
 */
class InsertBuilder : public detail::QueryBuilder<InsertBuilder>
{
public:
   InsertBuilder(DatabaseConnection db, const std::string& table)
   : QueryBuilder(db, table)
   {
      // initializers only
   }

   // Constructs the SQL used to perform the insert
   std::string toSQL() const
   {
      if (empty())
         return "";

      std::ostringstream ss;
      ss << buildInsertQuery();

      if (!conflictKeys.empty())
      {
         using namespace detail;
         ss << " ON CONFLICT (" << commaJoin(conflictKeys, detail::identity) << ") DO ";
         if (conflictNoUpdate.size() < nodes.size())
            ss << "UPDATE " << buildSetClause(conflictNoUpdate);
         else
            ss << "NOTHING";
      }

      return ss.str();
   }

   // Constructs a Query object to perform the insert and binds the provided values to it
   Query build()
   {
      Query query(toSQL(), db->session());
      bindAll(query, nodes);
      return query;
   }

   // Transforms the insert query into an upsert operation.
   //
   // The ON CONFLICT (...) DO UPDATE clause will contain all columns added to the builder
   // except for columns named in `keys` and `noUpdate`.
   //
   // Parameters:
   //    keys: The set of columns used in the table's UNIQUE constraint
   //    noUpdate: Columns that should not be updated if the row already exists
   InsertBuilder& onConflictUpdate(const std::vector<std::string>& keys, const std::vector<std::string>& noUpdate = {})
   {
      conflictKeys = keys;
      conflictNoUpdate = keys;
      conflictNoUpdate.insert(conflictNoUpdate.end(), noUpdate.begin(), noUpdate.end());
      return *this;
   }

protected:
   std::vector<std::string> conflictKeys;
   std::vector<std::string> conflictNoUpdate;
};

/**
 * Object to construct an `UPDATE` query.
 *
 * Example usage:
 *    UpdateBuilder builder(dbConnection, "table_name");
 *    builder.add("column_a", value)
 *           .add("column_b", value)
 *           .where("column_c", value);
 *    Query query = builder.build();
 *
 * NOTE: Don't write `Query query = UpdateBuilder(...)....build()` because
 * the bound values will be deleted before SOCI can execute the query.
 */
class UpdateBuilder : public detail::QueryBuilder<UpdateBuilder>
{
public:
   UpdateBuilder(DatabaseConnection db, const std::string& table)
   : QueryBuilder(db, table)
   {
      // initializers only
   }

   // Restricts the update to only affect rows where the specified column contains
   // the specified value. Multiple where() calls are combined with `AND`.
   template <typename T>
   UpdateBuilder& where(const std::string& column, T value)
   {
      auto node = new detail::QBNode<T>(column, value);
      whereClauses.push_back(node);
      return *this;
   }

   // As where(), but no condition is added if the provided value is not set.
   template <typename T>
   UpdateBuilder& whereIfSet(const std::string& column, boost::optional<T> value)
   {
      if (value.has_value())
         return where(column, *value);
      return *this;
   }

   // Constructs the SQL used to perform the update
   std::string toSQL() const
   {
      std::ostringstream ss;
      ss << "UPDATE " << table << buildSetClause();
      if (!whereClauses.empty()) {
         ss << " WHERE ";
         bool first = true;
         for (auto node : whereClauses)
         {
            if (first)
               first = false;
            else
               ss << " AND ";
            ss << node->column << " = :where_" << node->column;
         }
      }
      return ss.str();
   }

   // Constructs a Query object to perform the update and binds the provided values to it
   Query build()
   {
      Query query(toSQL(), db->session());
      bindAll(query, nodes);
      bindAll(query, whereClauses, "where_");
      return query;
   }

protected:
   std::vector<detail::QBBaseNode*> whereClauses;
};

} // namespace database
} // namespace core
} // namespace rstudio

#endif // CORE_QUERYBUILDER_HPP
