/*
 * database_utils.go
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

package store

import (
	"database/sql"
	"fmt"
	"log/slog"
	"regexp"

	"github.com/jackc/pgx/v5/pgconn"
)

// InitializeDatabase restores a database to a clean slate and then populates it with
// Workbench's database schema. It is primarily intended for testing.
// This function can be used by both UserStore and GroupStore.
func InitializeDatabase(db *sql.DB, provider, username string) error {
	if provider == "sqlite" {
		// For SQLite, drop all existing database objects dynamically
		if err := dropAllSQLiteObjects(db); err != nil {
			return err
		}

		// sqlite can ingest CreateTables.sqlite directly.
		_, err := db.Exec(createTablesSqlite)
		return err
	}

	// For PostgreSQL, we need to recreate the schema
	if _, err := db.Exec(`DROP SCHEMA public CASCADE`); err != nil {
		return err
	}
	if _, err := db.Exec(`CREATE SCHEMA public`); err != nil {
		return err
	}
	if _, err := db.Exec(fmt.Sprintf(`GRANT ALL ON SCHEMA public TO %s`,
		username)); err != nil {
		return err
	}
	if _, err := db.Exec(`GRANT ALL ON SCHEMA public TO public`); err != nil {
		return err
	}

	// pgx doesn't support sending multiple statements in one command so we
	// have to break up CreateTables.postgresql into individual statements.
	// This seems fragile but we do *exactly* the same thing on the C++
	// side, down to the same regular expression -- so it should be
	// consistent in its fragility, at least.
	tx, err := db.Begin()
	if err != nil {
		return err
	}
	defer tx.Rollback()
	re := regexp.MustCompile(`;[ \t\r\f\v]*\n`)
	for _, stmt := range re.Split(createTablesPostgres, -1) {
		if _, err := tx.Exec(stmt); err != nil {
			return err
		}
	}
	return tx.Commit()
}

// CreateDatabaseConnection creates a database connection and sets up the update listener.
// This function can be used by both UserStore and GroupStore to avoid code duplication.
func CreateDatabaseConnection(options *Options, updateTable string, onUpdate func(), onError func(error)) (*sql.DB, *DbUpdateListener, error) {
	var err error
	var conn *sql.DB
	var listener *DbUpdateListener

	switch options.Provider {
	case "memory":
		// Use shared cache in-memory database so multiple connections see the same data
		conn, err = sql.Open("sqlite3", "file::memory:?cache=shared")
		if err == nil {
			// Enable foreign key constraints for SQLite
			_, err = conn.Exec("PRAGMA foreign_keys = ON")
		}
	case "sqlite":
		conn, err = sql.Open("sqlite3", options.File)
		if err == nil {
			// Enable foreign key constraints for SQLite
			_, err = conn.Exec("PRAGMA foreign_keys = ON")
		}
	case "postgresql":
		conn, err = sql.Open("pgx", options.GetConnectionStr())
		listener = NewDbUpdateListener(updateTable)
		listener.Listen(conn, func(notification *pgconn.Notification) {
			slog.Debug("Received update from database, clearing cache", "table", updateTable)
			onUpdate()
		}, func(err error) {
			slog.Error("Error listening for database updates, disabling cache, restart required to re-enable",
				"error", err, "table", updateTable)
			onError(err)
		})
	default:
		return nil, nil, fmt.Errorf("unsupported database provider: '%s'", options.Provider)
	}

	if err != nil {
		return nil, nil, err
	}

	return conn, listener, nil
}

// dropAllSQLiteObjects drops all tables, indexes, triggers, and views from a SQLite database
func dropAllSQLiteObjects(db *sql.DB) error {
	// First, disable foreign key constraints to allow dropping tables in any order
	if _, err := db.Exec("PRAGMA foreign_keys = OFF"); err != nil {
		return fmt.Errorf("failed to disable foreign keys: %w", err)
	}

	// Drop all triggers
	rows, err := db.Query(`
		SELECT name FROM sqlite_master 
		WHERE type = 'trigger' AND name NOT LIKE 'sqlite_%'
	`)
	if err != nil {
		return fmt.Errorf("failed to query triggers: %w", err)
	}

	var triggers []string
	for rows.Next() {
		var name string
		if err := rows.Scan(&name); err != nil {
			rows.Close()
			return fmt.Errorf("failed to scan trigger name: %w", err)
		}
		triggers = append(triggers, name)
	}
	rows.Close()

	for _, trigger := range triggers {
		if _, err := db.Exec(fmt.Sprintf("DROP TRIGGER IF EXISTS %s", trigger)); err != nil {
			return fmt.Errorf("failed to drop trigger %s: %w", trigger, err)
		}
	}

	// Drop all views
	rows, err = db.Query(`
		SELECT name FROM sqlite_master 
		WHERE type = 'view'
	`)
	if err != nil {
		return fmt.Errorf("failed to query views: %w", err)
	}

	var views []string
	for rows.Next() {
		var name string
		if err := rows.Scan(&name); err != nil {
			rows.Close()
			return fmt.Errorf("failed to scan view name: %w", err)
		}
		views = append(views, name)
	}
	rows.Close()

	for _, view := range views {
		if _, err := db.Exec(fmt.Sprintf("DROP VIEW IF EXISTS %s", view)); err != nil {
			return fmt.Errorf("failed to drop view %s: %w", view, err)
		}
	}

	// Drop all indexes (except auto-indexes which are dropped with tables)
	rows, err = db.Query(`
		SELECT name FROM sqlite_master 
		WHERE type = 'index' AND name NOT LIKE 'sqlite_%'
	`)
	if err != nil {
		return fmt.Errorf("failed to query indexes: %w", err)
	}

	var indexes []string
	for rows.Next() {
		var name string
		if err := rows.Scan(&name); err != nil {
			rows.Close()
			return fmt.Errorf("failed to scan index name: %w", err)
		}
		indexes = append(indexes, name)
	}
	rows.Close()

	for _, index := range indexes {
		if _, err := db.Exec(fmt.Sprintf("DROP INDEX IF EXISTS %s", index)); err != nil {
			return fmt.Errorf("failed to drop index %s: %w", index, err)
		}
	}

	// Drop all tables
	rows, err = db.Query(`
		SELECT name FROM sqlite_master 
		WHERE type = 'table' AND name NOT LIKE 'sqlite_%'
	`)
	if err != nil {
		return fmt.Errorf("failed to query tables: %w", err)
	}

	var tables []string
	for rows.Next() {
		var name string
		if err := rows.Scan(&name); err != nil {
			rows.Close()
			return fmt.Errorf("failed to scan table name: %w", err)
		}
		tables = append(tables, name)
	}
	rows.Close()

	for _, table := range tables {
		if _, err := db.Exec(fmt.Sprintf("DROP TABLE IF EXISTS %s", table)); err != nil {
			return fmt.Errorf("failed to drop table %s: %w", table, err)
		}
	}

	// Re-enable foreign key constraints
	if _, err := db.Exec("PRAGMA foreign_keys = ON"); err != nil {
		return fmt.Errorf("failed to re-enable foreign keys: %w", err)
	}

	return nil
}
