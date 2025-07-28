/*
 * AuditDatabase.cpp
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

#include <server_core/AuditDatabase.hpp>

#include <server_core/DatabaseConstants.hpp>
#include <server_core/DatabaseUtils.hpp>
#include <server_core/ServerDatabase.hpp>

#include <shared_core/system/User.hpp>

#include <core/Settings.hpp>
#include <core/system/Xdg.hpp>

#include <boost/optional.hpp>

namespace rstudio {
namespace server_core {
namespace database {
namespace audit {

using namespace core;

constexpr const char* kConfigFile = "audit-database.conf";
constexpr const char* kDatabaseMigrationsRootDir = "db/audit";

namespace {

/**
 * Helper class for managing PostgreSQL database creation for any new database using an existing PostgreSQL connection.
 */
class PostgreSQLDatabaseCreator
{
public:
   /**
    * @param newDatabaseName The name of the new database to create.
    */
   explicit PostgreSQLDatabaseCreator(const std::string& newDatabaseName)
      : newDatabaseName_(newDatabaseName)
   {
   }

   /**
    * Checks if the PostgreSQL database exists and creates it if necessary.
    * This method coordinates the entire database creation workflow.
    * 
    * @param pConnection The PostgreSQL connection to use for the creation.
    * @param created [out] Set to true if the database was created, false if it already existed.
    * 
    * @return Success if database exists or was created successfully, error with detailed message if creation failed
    */
   core::Error ensureDatabaseExists(boost::shared_ptr<core::database::IConnection> pConnection, bool& created)
   {
      // Step 1: Validate the database connection
      core::Error error = validateConnection(pConnection);
      if (error)
         return error;

      // Step 2: Check if connection is PostgreSQL
      error = validatePostgreSQLConnection(pConnection);
      if (error)
         return error;
      
      // Step 3: Check if the new database already exists
      bool databaseExists = false;
      error = checkDatabaseExists(pConnection, databaseExists);
      if (error)
         return error;

      if (databaseExists)
      {
         return core::Success(); // Database already exists
      }

      // Step 4: Check if the provided connection has permission to create databases
      bool hasCreatePermission = false;
      error = checkCreateDatabasePermission(pConnection, hasCreatePermission);
      if (error)
      {
         return core::Error(
            boost::system::errc::permission_denied,
            "New Database Creation: Unable to verify database creation permissions: " + error.getMessage(),
            ERROR_LOCATION);
      }

      if (!hasCreatePermission)
      {
         return core::Error(
            boost::system::errc::permission_denied,
            "New Database Creation: Provided database connection lacks CREATE DATABASE permissions required for new database creation",
            ERROR_LOCATION);
      }

      // Step 5: Create the database
      error = createDatabase(pConnection);
      if (error)
      {
         return core::Error(
            boost::system::errc::io_error,
            "New Database Creation: Failed to create new database '" + newDatabaseName_ + "': " + error.getMessage(),
            ERROR_LOCATION);
      }

      // Step 6: Sanity check to ensure the database was created
      created = false;
      error = checkDatabaseExists(pConnection, created);
      if (error)
      {
         return core::Error(
            boost::system::errc::io_error,
            "Failed to verify new database creation: " + error.getMessage(),
            ERROR_LOCATION);
      }

      if (!created)
      {
         return core::Error(
            boost::system::errc::io_error,
            "New database '" + newDatabaseName_ + "' was not created successfully",
            ERROR_LOCATION);
      }
      
      LOG_INFO_MESSAGE("New PostgreSQL database '" + newDatabaseName_ + "' created successfully.");
      return core::Success();
   }

private:
   /**
    * Validates that the database connection is valid.
    * 
    * @param pConnection Database connection to validate
    * @return Success if connection is valid, error otherwise
    */
   core::Error validateConnection(boost::shared_ptr<core::database::IConnection> pConnection)
   {
      if (!pConnection)
      {
         return core::Error(
            boost::system::errc::no_such_device,
            "New Database Creation: Invalid database connection provided",
            ERROR_LOCATION);
      }
      return core::Success();
   }

   /**
    * Validates that the connection is PostgreSQL.
    * 
    * @param connection Database connection to validate
    * @return Success if connection is PostgreSQL, error otherwise
    */
   core::Error validatePostgreSQLConnection(boost::shared_ptr<core::database::IConnection> pConnection)
   {
      if (pConnection->driver() != core::database::Driver::Postgresql)
      {
         return core::Error(
            boost::system::errc::operation_not_supported,
            "New Database Creation is only supported for PostgreSQL connections",
            ERROR_LOCATION);
      }
      return core::Success();
   }

   /**
    * Checks if the specified database exists in PostgreSQL.
    *
    * @param pConnection Database connection to use for the check
    * @param exists [out] Set to true if database exists, false otherwise
    * @return Success if check completed successfully, error if check failed
    */
   core::Error checkDatabaseExists(boost::shared_ptr<core::database::IConnection> pConnection, bool& exists)
   {
      exists = false;

      core::database::Query query = pConnection->query(
         "SELECT 1 FROM pg_database WHERE datname = :database_name");
      query.withInput(newDatabaseName_, "database_name");

      core::database::Rowset rowset;
      core::Error error = pConnection->execute(query, rowset);
      if (error)
         return error;

      exists = (rowset.begin() != rowset.end());
      return core::Success();
   }

   /**
    * Checks if the current user has permission to create databases.
    *
    * @param pConnection PostgreSQL connection to use for the check
    * @param hasPermission [out] Set to true if user can create databases, false otherwise
    * @return Success if check completed successfully, error if check failed
    */
   core::Error checkCreateDatabasePermission(boost::shared_ptr<core::database::IConnection> pConnection, bool& hasPermission)
   {
      hasPermission = false;

      // Check rolcreatedb permission using pg_roles system catalog
      core::database::Query query = pConnection->query(
         "SELECT CASE WHEN rolcreatedb THEN 1 ELSE 0 END FROM pg_roles WHERE rolname = current_user");
      
      core::database::Rowset rowset;
      core::Error error = pConnection->execute(query, rowset);
      if (error)
         return error;
      
      auto iter = rowset.begin();
      if (iter != rowset.end())
      {
         const core::database::Row& permRow = *iter;
         if (permRow.size() > 0)
         {
            try
            {
               int canCreate = permRow.get<int>(0);
               hasPermission = (canCreate != 0);
            }
            catch (const std::exception&)
            {
               // If we can't parse the result, assume no permission
               hasPermission = false;
            }
         }
      }
      
      return core::Success();
   }

   /**
    * Creates the database using the provided connection.
    *
    * @param pConnection PostgreSQL connection with create database permissions
    * @return Success if database created, error otherwise
    */
   core::Error createDatabase(boost::shared_ptr<core::database::IConnection> pConnection)
   {
      // Use executeStr for DDL statements like CREATE DATABASE
      std::string createSql = "CREATE DATABASE \"" + newDatabaseName_ + "\"";

      core::Error error = pConnection->executeStr(createSql);
      if (error)
      {
         return core::Error(
            boost::system::errc::io_error,
            "New Database Creation: Failed to create new database '" + newDatabaseName_ + "': " + error.getMessage(),
            ERROR_LOCATION);
      }

      return core::Success();
   }

   std::string newDatabaseName_;
};

}

// static shared pointer to hold singleton Audit DB instance
boost::shared_ptr<IAuditDatabase> s_auditDb;

class AuditDatabase::Impl
{
public:
   Impl(const core::FilePath& configFile,
        const boost::optional<core::system::User>& fileUser,
        const core::FilePath& migrationsPath,
        const boost::shared_ptr<core::database::ConnectionPool> pConnectionPool) :
      configFile_(configFile),
      options_(core::database::ProviderNotSpecifiedConnectionOptions()),
      fileUser_(fileUser),
      migrationsPath_(migrationsPath),
      initialized_(false),
      pConnectionPool_(pConnectionPool)
   {
   }

   core::Error initialize()
   {
      configFile_ = getConfigFilePath();
      // Early return if already initialized
      if (initialized_)
         return core::Success();      

      Settings settings;
      core::Error error = readConfiguration(settings);
      if (error)
         return error;

      error = applyOptionsFromSettings(settings);
      if (error)
      {
         return error;
      }

      auto provider = utils::getConfiguredDriver(options_);

      if (provider == core::database::Driver::Unknown)
      {
         return core::Error(
            boost::system::errc::protocol_error,
            "Either an unknown or no audit database provider was specified in configuration file: " + configFile_.getAbsolutePath() +
                          ". Audit database will not be enabled.",
            ERROR_LOCATION);
      }

      // Process the configuration options
      error = processConfiguration();
      if (error)
         return error;

      // Create the database if it does not exist and we have the permission to do so
      if (settings.getBool(kAutoCreateDatabase, false) && provider == core::database::Driver::Postgresql)
      {
         bool databaseCreated = false;
         boost::shared_ptr<core::database::IConnection> internalConnection = server_core::database::getConnection();
         if (internalConnection)
         {
            LOG_DEBUG_MESSAGE("Ensuring audit database exists...");
            PostgreSQLDatabaseCreator dbManager(kDefaultWorkbenchAuditDatabaseName);
            error = dbManager.ensureDatabaseExists(internalConnection, databaseCreated);
            if (error)
            {
               error.addOrUpdateProperty(
                  "audit_database_creation_error",
                  "Failed to create or verify audit database existence. Audit database will not be enabled.");
               return error;
            }

            // Success() means the database exists or was created successfully
            if (!databaseCreated)
            {
               LOG_DEBUG_MESSAGE("Audit database already exists, skipping creation.");
            }
            else
            {
               LOG_INFO_MESSAGE("Audit database created successfully.");
            }
         }
      }
         
      // Create the connection pool, if necessary
      if (pConnectionPool_ == nullptr)
      {
         // Determine pool size
         size_t poolSize;
         std::string poolSource;
         database::utils::determineConnectionPoolSize(options_, poolSize, poolSource);
         
         error = core::database::createConnectionPool(
            poolSize, options_, &pConnectionPool_);

         if (error)
            return error;
      }

      initialized_ = true;
      error = ensureSchemaUpToDate();
      if (error)
      {
         initialized_ = false;
         return error;
      }

      return core::Success();
   }

   core::Error getConnection(boost::shared_ptr<core::database::IConnection>* pConnection)
   {
      if (!initialized_)
      {
         return core::Error(
            boost::system::errc::protocol_error,
            "A connection to the Audit database was attempted before the database was initialized",
            ERROR_LOCATION);
      }

      *pConnection = pConnectionPool_->getConnection();

      return core::Success();
   }

   core::Error ensureSchemaUpToDate()
   {
      if (!initialized_)
      {
         return core::Error(
            boost::system::errc::protocol_error,
            "A schema update to the Audit database was attempted before the database was initialized",
            ERROR_LOCATION);
      }

      if (migrationsPath_.isEmpty())
      {
         // If migrations path is not set, use default path
         core::Error error = utils::migrationsDir(kDatabaseMigrationsRootDir, &migrationsPath_);
         if (error)
            return error;
      }

      boost::shared_ptr<core::database::IConnection> pConnection;
      core::Error error = getConnection(&pConnection);
      if (error)
         return error;

      // Use SchemaUpdater to apply migrations
      core::database::SchemaUpdater updater(pConnection, migrationsPath_);
      return updater.update();
   }

   FilePath getConfigFilePath(const std::string& auditDbConfigFilePath = "") const
   {
      FilePath optionsFile = !auditDbConfigFilePath.empty() ? 
         FilePath(auditDbConfigFilePath) : 
         core::system::xdg::findSystemConfigFile("audit database configuration", kConfigFile);

      return optionsFile;
   }

   bool isEnabled() const
   {
      return initialized_ && pConnectionPool_;
   }

   Error readConfiguration(Settings& settings)
   {
      return settings.initialize(configFile_);
   }

   Error applyOptionsFromSettings(const Settings& settings)
   {
      return utils::applyOptionsFromSettings(settings, &options_, kDefaultWorkbenchAuditDatabaseName, "");
   }

   Error processConfiguration()
   {
      return boost::apply_visitor(utils::ConnectionOptionsVisitor(fileUser_, configFile_, kDefaultWorkbenchAuditDatabaseName), options_);
   }

private:
   core::FilePath configFile_;
   core::database::ConnectionOptions options_;
   boost::optional<core::system::User> fileUser_;
   core::FilePath migrationsPath_;
   bool initialized_;
   boost::shared_ptr<core::database::ConnectionPool> pConnectionPool_;
};

// Public interface implementation
AuditDatabase::AuditDatabase(
   const core::FilePath& configFile,
   const boost::optional<core::system::User>& fileUser,
   const core::FilePath& migrationsPath) :
   pImpl_(std::make_unique<Impl>(configFile, fileUser, migrationsPath, nullptr))
{
}

AuditDatabase::AuditDatabase(
   const core::FilePath& configFile,
   const boost::optional<core::system::User>& fileUser,
   const core::FilePath& migrationsPath,
   const boost::shared_ptr<core::database::ConnectionPool>& pConnectionPool) :
   pImpl_(std::make_unique<Impl>(configFile, fileUser, migrationsPath, pConnectionPool))
{
}

AuditDatabase::~AuditDatabase() = default;

core::Error AuditDatabase::initialize()
{
   return pImpl_->initialize();
}

core::Error AuditDatabase::getConnection(boost::shared_ptr<core::database::IConnection>* pConnection)
{
   return pImpl_->getConnection(pConnection);
}

core::Error AuditDatabase::ensureSchemaUpToDate()
{
   return pImpl_->ensureSchemaUpToDate();
}

bool AuditDatabase::isEnabled() const
{
   return pImpl_->isEnabled();
}

// Factory function
core::Error createAuditDatabase(
   const core::FilePath& configFile,
   const boost::optional<core::system::User>& fileUser,
   const core::FilePath& migrationsPath,
   const boost::shared_ptr<core::database::ConnectionPool>& pConnectionPool,
   boost::shared_ptr<IAuditDatabase>& pAuditDb)
{
   boost::shared_ptr<AuditDatabase> pDb =
      boost::make_shared<AuditDatabase>(configFile, fileUser, migrationsPath, pConnectionPool);

   core::Error error = pDb->initialize();
   if (error)
      return error;

   pAuditDb = pDb;
   return core::Success();
}

core::Error createAuditDatabase(
   const core::FilePath& configFile,
   const boost::optional<core::system::User>& fileUser,
   const core::FilePath& migrationsPath,
   boost::shared_ptr<IAuditDatabase>& pAuditDb)
{
   return createAuditDatabase(
      configFile, 
      fileUser, 
      migrationsPath, 
      nullptr, // No pre-configured pool
      pAuditDb);
}

core::Error initialize(const std::string& configFile, const boost::optional<system::User>& serverUser)
{
   if (!s_auditDb)
   {
      boost::shared_ptr<IAuditDatabase> pAuditDb;
      core::Error error = createAuditDatabase(
         core::FilePath(configFile),
         serverUser, 
         core::FilePath(),
         pAuditDb);

      if (error)
      {
         // If there was an error initializing the audit database, log it
         // but return Success so we don't prevent the server from starting.
         core::log::logErrorAsInfo(error);
         return core::Success();
      }

      // Store the instance in the static shared pointer
      s_auditDb = pAuditDb;
   }

   return Success();
}

core::Error getConnection(boost::shared_ptr<core::database::IConnection> * pConnection)
{
   if (s_auditDb)
   {
      return s_auditDb->getConnection(pConnection);
   }

   core::Error error(boost::system::errc::operation_not_permitted, "Audit DB must be initialized before getConnection is called", ERROR_LOCATION);
   return error;
}

bool isEnabled()
{
   if (s_auditDb)
   {
      return s_auditDb->isEnabled();
   }

   // If the audit database is not initialized, it is not enabled
   return false;
}

} // namespace audit
} // namespace database
} // namespace server_core
} // namespace rstudio