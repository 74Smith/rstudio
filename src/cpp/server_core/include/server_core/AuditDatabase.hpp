/*
 * AuditDatabase.hpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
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

#ifndef SERVER_CORE_AUDIT_DATABASE_HPP
#define SERVER_CORE_AUDIT_DATABASE_HPP

#include <string_view>

#include <boost/optional.hpp>

#include <core/Database.hpp>

#include <shared_core/Error.hpp>

namespace rstudio {

namespace core {
namespace system {
class User;
} // namespace system
} // namespace core

namespace server_core {
namespace database {
namespace audit {

/**
* Interface for AuditDatabase operations.
*/
class IAuditDatabase
{
public:
   virtual ~IAuditDatabase() = default;

   /**
   * Initializes the audit database connection.
   * 
   * @return Error on failure, Success() otherwise.
   */
   virtual core::Error initialize() = 0;

   /**
   * Gets a database connection from the connection pool.
   * 
   * @param pConnection Pointer to hold the acquired connection.
   * @return Error on failure, Success() otherwise.
   */
   virtual core::Error getConnection(boost::shared_ptr<core::database::IConnection>* pConnection) = 0;

   /**
   * Ensures the database schema is up-to-date.
   * 
   * @return Error on failure, Success() otherwise.
   */
   virtual core::Error ensureSchemaUpToDate() = 0;

   /**
   * Returns whether the audit database is enabled and available.
   */
   virtual bool isEnabled() const = 0;
};

/**
* Concrete implementation of the AuditDatabase Interface.
*/
class AuditDatabase : public IAuditDatabase
{
public:
   /**
   * Constructor for AuditDatabase.
   * 
   * @param configFile Path to the audit database configuration file.
   * @param fileUser Optional user account that should own the database file (SQLite only).
   * @param migrationsPath Path to SQL migration files for database schema.
   */
   AuditDatabase(const core::FilePath& configFile,
                  const boost::optional<core::system::User>& fileUser,
                  const core::FilePath& migrationsPath);

   /**
   * Constructor for AuditDatabase.
   * 
   * @param configFile Path to the audit database configuration file.
   * @param fileUser Optional user account that should own the database file (SQLite only).
   * @param migrationsPath Path to SQL migration files for database schema.
   * @param pConnectionPool (optional) Shared pointer to a pre-configured connection pool.
   */
   AuditDatabase(const core::FilePath& configFile,
                 const boost::optional<core::system::User>& fileUser,
                 const core::FilePath& migrationsPath,
                 const boost::shared_ptr<core::database::ConnectionPool>& pConnectionPool);

   virtual ~AuditDatabase();

   // IAuditDatabase implementation
   core::Error initialize() override;
   core::Error getConnection(boost::shared_ptr<core::database::IConnection>* pConnection) override;
   core::Error ensureSchemaUpToDate() override;
   bool isEnabled() const override;

   // Disable copying
   AuditDatabase(const AuditDatabase&) = delete;
   AuditDatabase& operator=(const AuditDatabase&) = delete;

private:
   // Private implementation class
   class Impl;
   std::unique_ptr<Impl> pImpl_;
};

/**
* Create an audit database instance.
*
* @param configFile Path to the audit database configuration file.
* @param fileUser Optional user account that should own the database 
* @param migrationsPath Path to SQL migration files for database schema.
* @param pAuditDb Reference to a shared pointer that will hold the created AuditDatabase instance.
* @return Error on failure, Success() otherwise.
*/
core::Error createAuditDatabase(
   const core::FilePath& configFile,
   const boost::optional<core::system::User>& fileUser,
   const core::FilePath& migrationsPath,
   boost::shared_ptr<IAuditDatabase>& pAuditDb);

// get the configured driver
core::database::Driver getConfiguredDriver(core::database::ConnectionOptions options);

// get the configured driver
// this method can be called before initialization to peak to see
// which type of database would be used after initialization
core::database::Driver getConfiguredDriver(const std::string& databaseConfigFile = std::string());

// Get the configured options
// this method can be called after initialization to 
// see the configured database connection options
// returns boost::none if accessed before initialization
boost::optional<core::database::ConnectionOptions> getConnectionOptions();

boost::shared_ptr<core::database::IConnection> getConnection();
bool getConnection(const boost::posix_time::time_duration& waitTime,
                   boost::shared_ptr<core::database::IConnection>* pConnection);

core::Error initialize(const std::string& databaseConfigFile, const boost::optional<core::system::User>& serverUser);

} // namespace audit
} // namespace database
} // namespace server_core
} // namespace rstudio

#endif // SERVER_CORE_AUDIT_DATABASE_HPP
