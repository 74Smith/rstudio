# DB Migration Tests

This directory contains tests for the database migration functionality between SQLite and PostgreSQL.

## PostgreSQL Requirements

The tests are designed to work with the PostgreSQL instance that's already configured in the RStudio Pro devcontainer environment. 

### PostgreSQL Configuration Used by Tests

- **Host:** `postgresql`
- **Port:** `5432`
- **Admin Database:** `postgres` (used for creating test databases)
- **Username:** `rstudio`
- **Password:** `rstudio`

The tests create isolated, temporary test databases with unique names for each test run. These databases are automatically cleaned up after the tests complete. The naming convention for test databases is `migrate_test_[timestamp]`.