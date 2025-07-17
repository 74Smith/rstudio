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

      if (utils::getConfiguredDriver(options_) == core::database::Driver::Unknown)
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
         
      // Create the connection pool, if necessary
      if (pConnectionPool_ == nullptr)
      {
         // Determine pool size
         size_t poolSize;
         std::string poolSource;
         database::utils::determineConnectionPoolSize(options_, poolSize, poolSource);

         LOG_DEBUG_MESSAGE("Determined audit database connection pool size: " + std::to_string(poolSize) +
                           " (source: " + poolSource + ")");
         
         error = core::database::createConnectionPool(
            poolSize, options_, &pConnectionPool_);

         if (error)
            return error;
      }

      // Get a connection to initialize schema
      boost::shared_ptr<core::database::IConnection> pConnection = pConnectionPool_->getConnection();

      // Check PostgreSQL version if applicable
      if (pConnection->driver() == core::database::Driver::Postgresql)
      {
         database::utils::validateMinimumPostgreSqlVersion(pConnection);
      }

      initialized_ = true;
      error = ensureSchemaUpToDate();
      if (error)
      {
         initialized_ = false;
         return error;
      }

      LOG_INFO_MESSAGE("Audit database initialized successfully with config file: " + configFile_.getAbsolutePath());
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

   LOG_DEBUG_MESSAGE("Creating audit database instance with config file: " + configFile.getAbsolutePath());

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
         LOG_ERROR(error);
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

} // namespace audit
} // namespace database
} // namespace server_core
} // namespace rstudio