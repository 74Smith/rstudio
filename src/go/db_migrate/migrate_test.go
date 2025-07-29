/*
* migrate_test.go
*
* Copyright (C) 2024 by Posit Software, PBC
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

package main

import (
	"fmt"
	"testing"
	"time"

	"github.com/rstudio/rstudio-pro/src/go/common"
	"github.com/rstudio/rstudio-pro/src/go/db_migrate/store"
)

// setupTestDatabase creates a dedicated test database for isolation
func setupTestDatabase(t *testing.T) (*store.DBState, func()) {
	// Connect to postgres to create test database
	adminDB, err := store.NewDB(&common.DBOptions{
		Provider:      "postgresql",
		Database:      "postgres",
		Username:      "rstudio",
		Password:      "rstudio",
		ConnectionStr: "host=postgresql port=5432 dbname=postgres user=rstudio password=rstudio", // pragma: allowlist secret
	})
	if err != nil {
		t.Fatalf("Failed to connect to postgres database: %v", err)
	}

	// Create a unique test database
	testDBName := fmt.Sprintf("migrate_test_%d", time.Now().UnixNano())
	_, err = adminDB.DB().Exec(fmt.Sprintf("DROP DATABASE IF EXISTS %s", testDBName))
	if err != nil {
		adminDB.DB().Close()
		t.Fatalf("Failed to drop test database: %v", err)
	}
	
	_, err = adminDB.DB().Exec(fmt.Sprintf("CREATE DATABASE %s", testDBName))
	if err != nil {
		adminDB.DB().Close()
		t.Fatalf("Failed to create test database: %v", err)
	}

	// Connect to the test database
	testDB, err := store.NewDB(&common.DBOptions{
		Provider:      "postgresql",
		Database:      testDBName,
		Username:      "rstudio",
		Password:      "rstudio",
		ConnectionStr: fmt.Sprintf("host=postgresql port=5432 dbname=%s user=rstudio password=rstudio", testDBName),
	})
	if err != nil {
		_, _ = adminDB.DB().Exec(fmt.Sprintf("DROP DATABASE IF EXISTS %s", testDBName))
		adminDB.DB().Close()
		t.Fatalf("Failed to connect to test database: %v", err)
	}

	// Return database and cleanup function
	return testDB, func() {
		testDB.DB().Close()
		_, _ = adminDB.DB().Exec(fmt.Sprintf("DROP DATABASE IF EXISTS %s", testDBName))
		adminDB.DB().Close()
	}
}

// setupTestTables creates the test tables in both databases
func setupTestTables(sqliteDB, pgDB *store.DBState, t *testing.T) {
	// Create tables in SQLite
	sqliteSql := `
		CREATE TABLE composite_pk_table (
			id1 INTEGER NOT NULL,
			id2 INTEGER NOT NULL,
			data TEXT,
			PRIMARY KEY (id1, id2)
		);
		CREATE TABLE schema_version (
			current_version TEXT NOT NULL,
			release_name TEXT NOT NULL
		);
		INSERT INTO composite_pk_table (id1, id2, data) VALUES (1, 1, 'row1');
		INSERT INTO composite_pk_table (id1, id2, data) VALUES (1, 2, 'row2');
		INSERT INTO composite_pk_table (id1, id2, data) VALUES (2, 1, 'row3');
		INSERT INTO schema_version (current_version, release_name) VALUES ('1', 'test');
	`
	
	if _, err := sqliteDB.DB().Exec(sqliteSql); err != nil {
		t.Fatalf("Failed to create SQLite tables: %v", err)
	}

	// Create tables in PostgreSQL
	pgSql := `
		DROP TABLE IF EXISTS composite_pk_table CASCADE;
		DROP TABLE IF EXISTS schema_version CASCADE;
		
		CREATE TABLE composite_pk_table (
			id1 INTEGER NOT NULL,
			id2 INTEGER NOT NULL,
			data TEXT,
			PRIMARY KEY (id1, id2)
		);
		
		CREATE TABLE schema_version (
			current_version TEXT NOT NULL,
			release_name TEXT NOT NULL
		);
		
		INSERT INTO schema_version (current_version, release_name) VALUES ('1', 'test');
	`
	
	if _, err := pgDB.DB().Exec(pgSql); err != nil {
		t.Fatalf("Failed to create PostgreSQL tables: %v", err)
	}
}

// setupMigrationState creates and initializes a MigrationState for testing
func setupMigrationState(sqliteDB, pgDB *store.DBState, t *testing.T) *MigrationState {
	// Create options
	options := &MigrateOptions{
		DBOptions: common.DBOptions{
			Provider:      "postgresql",
			File:          ":memory:",
			Username:      "rstudio",
			Password:      "rstudio",
			ConnectionStr: fmt.Sprintf("host=postgresql port=5432 user=rstudio password=rstudio"),
		},
	}

	// Initialize state
	state := NewMigrationState(options, sqliteDB, pgDB)

	// Set up tables for testing
	state.tables = []Table{{Name: "composite_pk_table"}, {Name: "schema_version"}}
	state.colMeta = map[string]map[string]ColMeta{
		"composite_pk_table": {},
		"schema_version":     {},
	}
	state.skipTables = map[string]bool{}

	// Fetch column metadata
	rows, err := sqliteDB.DB().Queryx("SELECT * FROM pragma_table_info('composite_pk_table')")
	if err != nil {
		t.Fatalf("Failed to get column info: %v", err)
	}

	for rows.Next() {
		var col ColMeta
		if err = rows.StructScan(&col); err != nil {
			t.Fatalf("Failed to scan column metadata: %v", err)
		}
		state.colMeta["composite_pk_table"][col.Name] = col
	}
	rows.Close()

	// Set up PostgreSQL column metadata
	state.psqlColMeta = map[string]map[string]ColMetaPsql{
		"composite_pk_table": {
			"id1":  {Name: "id1"},
			"id2":  {Name: "id2"},
			"data": {Name: "data"},
		},
	}
	
	return state
}

// TestCompositePrimaryKeys tests the handling of composite primary keys in the migration
func TestCompositePrimaryKeys(t *testing.T) {
	// Create SQLite in-memory database
	sqliteDB, err := store.NewDB(&common.DBOptions{Provider: "memory"})
	if err != nil {
		t.Fatalf("Failed to create SQLite database: %v", err)
	}
	defer sqliteDB.DB().Close()

	// Create isolated PostgreSQL test database
	pgDB, cleanup := setupTestDatabase(t)
	defer cleanup()

	// Setup test tables in both databases
	setupTestTables(sqliteDB, pgDB, t)

	// Create and initialize migration state
	state := setupMigrationState(sqliteDB, pgDB, t)

	// Run migration
	if err = state.Migrate(); err != nil {
		t.Fatalf("Migration failed: %v", err)
	}

	// Verify migration - should succeed with our fixed implementation
	if err = state.Verify(); err != nil {
		t.Fatalf("Verification failed with composite primary keys: %v", err)
	}
}