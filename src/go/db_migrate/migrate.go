/*
* migrate.go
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
	"bufio"
	"database/sql"
	"path"
	"time"

	"errors"
	"fmt"
	"os"
	"regexp"
	"sort"
	"strings"

	"github.com/rstudio/rstudio-pro/src/go/db_migrate/store"
)

type MigrationState struct {
  tables      []Table
  skipTables  map[string]bool
  colMeta     map[string]map[string]ColMeta
  psqlColMeta map[string]map[string]ColMetaPsql
  options     *MigrateOptions
  sqlite3     *store.DBState
  postgres    *store.DBState
  log         Printer
}

func NewMigrationState(options *MigrateOptions, sqlite3 *store.DBState, postgres *store.DBState) *MigrationState {
  return &MigrationState {
    tables:      []Table{},
    skipTables:  map[string]bool{},
    colMeta:     map[string]map[string]ColMeta{},
    psqlColMeta: map[string]map[string]ColMetaPsql{},
    options:     options,
    sqlite3:     sqlite3,
    postgres:    postgres,
    log:         func(a ...any) { fmt.Println(a...) },
  }
}

type Table struct {
  Name string `db:"name"`
}

type ColMeta struct {
  Cid        int            `db:"cid"`
  Name       string         `db:"name"`
  Type       string         `db:"type"`
  NotNull    bool           `db:"notnull"`
  DefaultVal sql.NullString `db:"dflt_value"`
  Primary    bool           `db:"pk"`
}

type ColMetaPsql struct {
  Name    string         `db:"column_name"`
  Default sql.NullString `db:"column_default"`
}

func tryAsHardAsPossibleToParseTimestamp(ts string) (time.Time, error) {
  // try to parse the timestamp in all available layouts
  formats := []string{
    time.DateTime,
    time.RFC3339,
    time.RFC3339Nano,
    time.RFC1123,
    time.RFC1123Z,
    time.RFC822,
    time.RFC822Z,
    time.RFC850,
    time.ANSIC,
    time.UnixDate,
    time.RubyDate,
  }

  for _, format := range formats {
    t, err := time.Parse(format, ts)
    if err == nil {
      return t, nil
    }
  }

  return time.Time{}, errors.New(fmt.Sprintf("could not parse timestamp: %v", ts))  
}

func (s *MigrationState) GetSchema(db *store.DBState) (string, string, error) {
  query := "SELECT current_version, release_name FROM schema_version ORDER BY current_version DESC LIMIT 1"
  s.log(query)
  driver := db.DB().DriverName()
  var schemaVer string
  var releaseName string
  err := db.DB().QueryRow(query).Scan(&schemaVer, &releaseName)
  if (err != nil) {
    s.log(fmt.Sprintf("Error reading schema version from %v: %v", driver, err))
    return "", "", err
  }
  if len(schemaVer) == 0 {
    message := fmt.Sprintf("could not get schema version (empty) from %v", driver)
    s.log(message)
    return "", "", errors.New(message)
  }

  return schemaVer, releaseName, nil
}

func (s *MigrationState) ParseCreateTablesSchema(filepath string) (string, error) {
  createTables, err := os.Open(filepath)
  defer createTables.Close()
  base := path.Base(filepath)
  if err != nil {
    s.log(fmt.Sprintf("could not open %v", base))
    return "", err
  }
  scanner := bufio.NewScanner(createTables)
  reg := regexp.MustCompile(`INSERT INTO schema_version \(current_version, release_name\) VALUES \('(\d+)'`)
  var schemaVer string
  for scanner.Scan() {
    line := scanner.Text()
    if strings.Contains(line, "INSERT INTO schema_version (current_version, release_name) VALUES") {
      schemaVer = reg.FindStringSubmatch(line)[1] 
      break
    }
  }

  if err != nil {
    s.log(fmt.Sprintf("could not parse the schema version from %v", base))
    return "", err
  }

  return schemaVer, nil
}

func (s *MigrationState) TableHasRows(db *store.DBState, table string) (bool, error) {
  result := map[string]any{}
  query := fmt.Sprintf("SELECT * FROM %v LIMIT 1", table)
  s.log(query)
  err := db.DB().QueryRowx(query).MapScan(result)

  if err == sql.ErrNoRows || len(result) == 0 {
    return false, nil
  }
  if err != nil {
    return false, err
  }

  return true, nil
}

func (s *MigrationState) CreateTables(db *store.DBState, filepath string) error {
  createTables, err := os.ReadFile(filepath)
  base := path.Base(filepath)
  if err != nil {
    return errors.New(fmt.Sprintf("could not open %v", base))
  }

  tx, err := db.DB().Beginx()
  defer tx.Rollback()
  if err != nil {
    s.log(fmt.Sprintf("could not start transaction for %v", base)) 
    return err
  }

  _, err = tx.Exec(string(createTables))
  s.log(string(createTables))
  if err != nil {
    s.log(fmt.Sprintf("could not execute create tables from %v", base))
    return err
  }

  err = tx.Commit()
  if err != nil {
    s.log(fmt.Sprintf("could not commit transaction for %v", base))
    return err
  }

  return nil
}
 
func (s* MigrationState) Prepare() error {

  options := s.options

  s.tables = []Table{}
  query := "SELECT name FROM sqlite_master WHERE type='table'"
  s.log(query)
  err := s.sqlite3.DB().Select(&s.tables, query)

  if err != nil {
    s.log(fmt.Sprintf("could not read tables from %v", options.File))
    return err
  }

  if len(s.tables) == 0 {
    s.log(fmt.Sprintf("no tables found in %v", options.File))
    s.log("no tables to migrate")
    return errors.New("no tables to migrate")
  }

  s.log(fmt.Sprintf("%+v", s.tables))
  if (err != nil) {
    return err
  }

  Bold()
  s.log("\n───── checking schema versions ─────");
  Reset()

  sqliteSchema, releaseName, err := s.GetSchema(s.sqlite3)
  if (err != nil) { return err }

  psqlSchema, err := s.ParseCreateTablesSchema("/usr/lib/rstudio-server/db/CreateTables.postgresql")
  if (err != nil) { return err }

  s.log(fmt.Sprintf("schema version for \"%v\"", releaseName))
  if (sqliteSchema != psqlSchema) {
    s.log(Red("⚠ schema versions do not match"))
    s.log(Red("  sqlite:  " + sqliteSchema + "\n"))
    s.log(Red("  postgres:" + psqlSchema + "\n"))
    return errors.New(fmt.Sprintf("Migration cannot proceed with mismatched schema versions. Please intsall the version of Workbench that matches the sqlite schema version: %v", releaseName))
  } else {
    s.log("schema versions match:", sqliteSchema)
  }

  Bold()
  s.log("\n───── checking current database ─────");
  Reset()

  currentDatabase := options.Database
  s.log("current_database:", currentDatabase)

  for _, table := range s.tables {

    hasRows, err := s.TableHasRows(s.postgres, table.Name)
    if !hasRows {
      s.log(Gray(fmt.Sprintf("no rows in table: %v, skipping", table.Name)))
      continue
    }
    if err != nil {
      s.log(Gray(fmt.Sprintf("could not query table: %v, skipping", table.Name)))
      continue
    }

    var response string
    s.log(fmt.Sprintf("\n\x1b[33mdata already exists in the \"%v\" database. \x1b[1mAll tables in this database will be dropped,\x1b[22m so please create a backup beforehand.", currentDatabase))
    print("Type in the name of the database to proceed: \x1b[1m")
    fmt.Scan(&response)
    Reset()
    s.log(response)

    if response != currentDatabase {
      message := fmt.Sprintf("Input \"%v\" did not match database name \"%v\". Migration aborted", response, currentDatabase)
      s.log(message)
      return errors.New(message)
    }
    s.log("proceeding")
    break
  }

  Bold()
  s.log("\n───── dropping postgres tables ─────")
  Reset()

  // have to use this approach in case there are other random tables in the database that
  // aren't necessarily in the sqlite database
  query = fmt.Sprintf("SELECT table_name FROM information_schema.tables WHERE table_schema='public'")
  rows, err := s.postgres.DB().Queryx(query)
  if err != nil {
    s.log("could not query postgres tables")
    return err
  }

  for rows.Next() {
    var tableName string
    err = rows.Scan(&tableName)
    if err != nil {
      s.log(Gray(fmt.Sprintf("could not read table name, skipping")))
      continue
    }
    query := fmt.Sprintf("DROP TABLE %v CASCADE", tableName)
    s.log(query)
    _, err = s.postgres.DB().Exec(query)
    if err != nil {
      s.log(Gray(fmt.Sprintf("could not drop table: %v, skipping", tableName)))
    }
  }

  rows.Close()

  s.log("dropped postgres tables")

  Bold()
  s.log("\n───── checking postgres drop tables ─────")
  Reset()

  for _, table := range s.tables {

    hasRows, err := s.TableHasRows(s.postgres, table.Name)
    if !hasRows{
      // expect an empty result
      continue
    }

    if err != nil {
      // table may not exist, but that's fine
      s.log(Gray(fmt.Sprintf("could not query table: %v, skipping", table.Name)))
      continue
    }

    s.log(fmt.Sprintf("table: %v was not dropped!", table.Name))
    return err
  }
  s.log("verified postgres drop tables");

  Bold()
  s.log("\n───── dropping postgres functions ─────")
  Reset()

  query = fmt.Sprintf("SELECT routine_name FROM information_schema.routines WHERE routine_type='FUNCTION' AND routine_schema='public'")
  s.log(query)
  rows, err = s.postgres.DB().Queryx(query)
  if err != nil {
    s.log("could not query postgres functions")
    return err
  }

  for rows.Next() {
    var functionName string
    err = rows.Scan(&functionName)
    if err != nil {
      s.log(Gray(fmt.Sprintf("could not read function name, skipping")))
      continue
    }
    query = fmt.Sprintf("DROP FUNCTION %v CASCADE", functionName)
    s.log(query)
    _, err = s.postgres.DB().Exec(query)
    if err != nil {
      s.log(Gray(fmt.Sprintf("could not drop function: %v, skipping", functionName)))
    }
  }

  rows.Close()

  s.log("dropped postgres functions")

  Bold()
  s.log("\n───── creating postgres tables ─────");
  Reset()
  
  err = s.CreateTables(s.postgres, "/usr/lib/rstudio-server/db/CreateTables.postgresql")
  if err != nil {
    s.log("could not create tables")
    return err
  }
  s.log("created postgres tables");

  Bold()
  s.log("\n───── checking postgres create ─────");
  Reset()

  for _, table := range s.tables {
    hasRows , err := s.TableHasRows(s.postgres, table.Name)
    if err != nil {
      s.log(Gray(fmt.Sprintf("could not query table: %v, skipping", table.Name)))
      continue
    }

    // this is a special case where we expect a row to exist directly following create
    if table.Name == "schema_version" {
      if !hasRows {
        return errors.New("no schema version data was found in schema_version table following table creation")
      }
      continue 
    }

    if hasRows {
      return errors.New(fmt.Sprintf("table \"%v\" contains data!", table.Name))
    }
  }
  s.log("verified create\n");

  // build column metatdata for each table from sqlite
  s.colMeta = map[string]map[string]ColMeta{}

  for _, table := range s.tables {
    s.colMeta[table.Name] = map[string]ColMeta{}

    query := fmt.Sprintf("SELECT * FROM pragma_table_info('%v')", table.Name)
    s.log(query)
    rows, err := s.sqlite3.DB().Queryx(query)

    count := 0
    for rows.Next() {
      var col ColMeta
      err = rows.StructScan(&col)
      count = count + 1

      if err != nil {
        s.log(err)
        return errors.New(fmt.Sprintf("could not read sqlite columns meta from %v", table.Name))
      }
      col.Type = strings.ToUpper(col.Type)
      s.colMeta[table.Name][col.Name] = col
    }

    if count == 0 {
      s.log(Gray(fmt.Sprintf("no columns in %v, skipping", table.Name)))
      continue
    }

    rows.Close()
  }
  
  Bold()
  s.log("\n───── checking postgres tables ─────");
  Reset()

  s.skipTables = map[string]bool{}
  foundMismatch := false

  for _, table := range s.tables {
    query := fmt.Sprintf("SELECT column_name, column_default FROM information_schema.columns WHERE table_name='%v'", table.Name)
    s.log(query)
    rows, err := s.postgres.DB().Queryx(query)

    colMap := map[string]ColMetaPsql{}

    var psqlCols []ColMetaPsql
    for rows.Next() {
      var col ColMetaPsql
      err = rows.StructScan(&col)
      if err != nil {
        s.log(err)
        return errors.New(fmt.Sprintf("could not read psql columns from %v", table.Name))
      }
      colMap[col.Name] = col
      psqlCols = append(psqlCols, col)
    }

    s.psqlColMeta[table.Name] = colMap

    rows.Close()

    sqliteCols := s.colMeta[table.Name]
    if len(psqlCols) != len(sqliteCols) {
      psqlColNames := []string{}
      sqliteColNames := []string{}
      for _, col := range psqlCols {
        psqlColNames = append(psqlColNames, col.Name)
      }
      for _, col := range sqliteCols {
        sqliteColNames = append(sqliteColNames, col.Name)
      }
      sort.Strings(psqlColNames)
      sort.Strings(sqliteColNames)
      s.log(Yellow(fmt.Sprintf("⚠ columns in %v do not match", table.Name)))
      s.log(Yellow(fmt.Sprintf("  sqlite:   [%v]", strings.Join(sqliteColNames, ", "))))
      s.log(Yellow(fmt.Sprintf("  postgres: [%v]", strings.Join(psqlColNames, ", "))))
      foundMismatch = true
      s.skipTables[table.Name] = true
      continue
    }
  }
  if (foundMismatch) {
    s.log(Yellow("\n⚠ a discrepancy was found between the columns in the sqlite and postgres tables"))
    s.log(Yellow("  this could be due to a prior Workbench upgrade-downgrade (a downgrade will not remove tables)."))
    s.log(Yellow("  we will attempt to migrate the data, but manual verification may be required after the migration is complete.\n"))
  }
  s.log("done checking tables");

  return nil
}

type sequenceName struct {
  Col string
  Seq string
}

func sequenceNames(table string, columns []ColMetaPsql) []sequenceName {
  seqRegex := regexp.MustCompile(`(?i)nextval\('([^']+)'[^)]+\)`)
  result := []sequenceName{}
  for _, col := range columns {
    if col.Default.Valid == false { continue }
    matches := seqRegex.FindStringSubmatch(col.Default.String)
    if len(matches) > 0 {
      result = append(result, sequenceName{ Col: col.Name, Seq: matches[1] })
    }
  }
  return result
}

func (s *MigrationState) UpdatePsqlSequences(table string) error {
  colMap := s.psqlColMeta[table]
  if colMap == nil {
    return nil
  }
  if len(colMap) == 0 {
    return nil
  }

  columns := []ColMetaPsql{}
  for _, col := range colMap {
    columns = append(columns, col)
  }

  seqNames := sequenceNames(table, columns)
  if len(seqNames) == 0 {
    return nil
  }

  for _, seq := range seqNames {
    s.log(fmt.Sprintf("updating sequence '%v' for column '%v' in '%v'", seq.Seq, seq.Col, table))
    query := fmt.Sprintf("SELECT setval('%v', COALESCE((SELECT MAX(%v) FROM %v), 0))", seq.Seq, seq.Col, table)
    s.log(query)

    _, err := s.postgres.DB().Exec(query)
    if err != nil {
      message := fmt.Sprintf("could not update sequence '%v' for column '%v' in '%v'", seq.Seq, seq.Col, table)
      s.log(message)
      return errors.New(message)
    }
  }

  return nil
}

func (s *MigrationState) Migrate() error {
  Bold()
  s.log("\n───── migrating tables ─────");
  Reset()

  for _, table := range s.tables {
    if len(table.Name) == 0 { continue }
    if (s.skipTables[table.Name] == true) { 
      s.log(Gray(fmt.Sprintf("skipping migration for table due to previous mismatch: %v", table.Name)))
      continue
    }
    if table.Name == "login_state" {
      s.log(Gray("skipping migration for table: login_state - this table is managed by triggers in postgres, and previous rows may be removed silently"))
      continue
    }

    if table.Name == "schema_version" {
      s.log(Gray("skipping migration for table: schema_version - this table is only modified during upgrades and should not be migrated"))
      continue
    }

    query := fmt.Sprintf("SELECT * FROM %v;", table.Name)
    s.log(query)
    rows, err := s.sqlite3.DB().Queryx(query)
    if err != nil {
      s.log(fmt.Sprintf("could not read sqlite table %v from %v", table.Name))
      return err
    }

    count := 0
    for rows.Next() {
      rowMap := map[string]any{}
      _ = rows.MapScan(rowMap)
      count = count + 1

      columns := []string{}
      values := []any{}
      placeholders := []string{}
      for column, value := range rowMap {
        if value == nil { continue }
        columns = append(columns, column)
        values = append(values, value)
        placeholders = append(placeholders, fmt.Sprintf("$%v", len(values)))
      }
      query := fmt.Sprintf("INSERT INTO %v (%v) VALUES (%v)", table.Name, strings.Join(columns, ","), strings.Join(placeholders, ","))
      s.log(query)
      s.log(fmt.Sprintf("%+v", values))
      _, err = s.postgres.DB().Exec(query, values...)
      if err != nil {
        s.log(fmt.Sprintf("could not insert row into table \"%v\"", table.Name))
        return err
      }
    }

    rows.Close()

    if count == 0 {
      s.log(Gray(fmt.Sprintf("no rows in source table: %v, skipping", table.Name)))
      s.skipTables[table.Name] = true
      continue
    }
  }

  s.log("\nupdating serial sequences");

  for _, table := range s.tables {
    if (s.skipTables[table.Name] == true) {
      s.log(Gray(fmt.Sprintf("no rows in source table: %v, skipping", table.Name)))
      continue
    }
    err := s.UpdatePsqlSequences(table.Name)
    if err != nil {
      return err
    }
  }

  s.log("\ndone migrating tables");

  return nil
}

func (s *MigrationState) RowMatches(tableName string, pkey string, sqliteRow map[string]any, psqlRow map[string]any) bool {
  rowMatches := true
  for col, val := range sqliteRow {

    colMatches := false
    // I'm going to skip the "last_modified" and "version" columns on "licensed_users" 
    // since they are updated by triggers and will always be different.
    // this may not be a good idea since it's table-specific, and cannot be inferred automatically
    if tableName == "licensed_users" && (col == "last_modified" || col == "version") { continue }

    psqlVal := psqlRow[col]
    if (val == nil && psqlVal == nil) { continue }

    // for some reason we've been using TIMESTAMP in postgres but not in sqlite
    // so handle all possible cases anyway in case that ever changes in the future
    switch psqlVal.(type) {
    case time.Time:
      switch val.(type) {
      case time.Time:
        colMatches = val.(time.Time).Equal(psqlVal.(time.Time))
      default:
        valTime, err := tryAsHardAsPossibleToParseTimestamp(val.(string)) 
        if err == nil {
          colMatches = valTime.Equal(psqlVal.(time.Time))
        } else {
          s.log(err)
          colMatches = psqlVal == val
        }
      }
    default:
      colMatches = psqlVal == val
    }

    if !colMatches {
      s.log(fmt.Sprintf("⚠ column \"%v\" does not match for row with primary key \"%v\" in table: %v", col, pkey, tableName))
      s.log(fmt.Sprintf("  sqlite:    %v (%T)", val, val))
      s.log(fmt.Sprintf("  postgres:  %v (%T)", psqlVal, psqlVal))
      rowMatches = false
    }

  }
  return rowMatches
}
  
func (s *MigrationState) Verify() error {
  Bold()
  s.log("\n───── verifying migration (by row count) ─────");
  Reset()
  foundMismatch := false
  for _, table := range s.tables {
    if table.Name == "login_state" {
      s.log(Gray("skipping table: login_state - postgres runs expiration triggers on this table, almost always causing row count discrepancies"))
      continue
    }
    if table.Name == "schema_version" {
      s.log(Gray("skipping table: schema_version - CreateTables creates rows in this table during upgrades, so row counts will differ"))
      continue
    }

    query := fmt.Sprintf("SELECT COUNT(*) FROM %v", table.Name)
    s.log(query)
    var sqliteCount int
    err := s.sqlite3.DB().QueryRowx(query).Scan(&sqliteCount)
    if err != nil {
      s.log("could not get row count from sqlite", table.Name)
      return err
    }

    var psqlCount int
    err = s.postgres.DB().QueryRowx(query).Scan(&psqlCount)
    if err != nil {
      s.log(Gray(fmt.Sprintf("could not get row count from postgres table: %v, skipping", table.Name)))
      continue
    }

    if sqliteCount != psqlCount {
      s.log(fmt.Sprintf("row counts do not match for table: %v", table.Name))
      s.log(fmt.Sprintf("sqlite:   %v", sqliteCount))
      s.log(fmt.Sprintf("postgres: %v", psqlCount))
      foundMismatch = true
    } 
  }
  if foundMismatch {
    s.log(Yellow("\n⚠ a discrepancy was found between the row counts in the sqlite and postgres tables"))
    s.log(Yellow("  this could be due to non-unique data in sqlite failing to insert into postgres uniquely"))
    s.log(Yellow("  or a postgres trigger processing rows silently"))
    s.log(Yellow("  manual review may be required"))
  } else {
    s.log(Green("\n✓ row counts match for valid tables"))
  }

  Bold()
  s.log("\n───── verifying migration (by direct query) ─────");
  Reset()

  foundMismatch = false
  for _, table := range s.tables {
    if (table.Name == "login_state" || table.Name == "schema_version") {
      s.log(Gray(fmt.Sprintf("\nskipping table: %v", table.Name)))
      continue
    }
    if (s.skipTables[table.Name] == true) {
      s.log(Gray(fmt.Sprintf("\nno rows in source table: %v, skipping", table.Name)))
      continue
    }

    s.log(fmt.Sprintf("\nchecking table: %v", table.Name))
    var pkey string
    for _, col := range s.colMeta[table.Name] {
      if !col.Primary { continue }
      pkey = col.Name 
      break
    }

    if len(pkey) == 0 {
      s.log(Gray(fmt.Sprintf("no primary key found for table: %v, skipping", table.Name)))
      continue
    }

    s.log("comparing:", pkey)

    page := 0
    page_size:= 32
    for {
      query := fmt.Sprintf("SELECT * FROM %v LIMIT %v OFFSET %v;", table.Name, page_size, page * page_size)
      s.log(query)
      sqliteRows, err := s.sqlite3.DB().Queryx(query)

      if err != nil {
        s.log(Gray(fmt.Sprintf("could not get rows from sqlite table: %v, skipping", table.Name)))
        break
      }

      count := 0
      for sqliteRows.Next() {
        sqliteRow := map[string]any{}
        err := sqliteRows.MapScan(sqliteRow)
        count = count + 1

        pkeyVal := sqliteRow[pkey]
        query := fmt.Sprintf("SELECT * FROM %v WHERE %v=$1", table.Name, pkey)
        s.log(fmt.Sprintf("SELECT * FROM %v WHERE %v=%v", table.Name, pkey, pkeyVal))
        psqlRow := map[string]any{}
        err = s.postgres.DB().QueryRowx(query, pkeyVal).MapScan(psqlRow)

        if err == sql.ErrNoRows {
          s.log(fmt.Sprintf("row with primary key: %v not found in postgres table: %v", pkey, table.Name))
          foundMismatch = true
          continue 
        }

        // break here because no following query to this table will work
        if err != nil {
          s.log(Gray(fmt.Sprintf("could not query postgres table: %v, skipping", table.Name)))
          break
        }

        if s.RowMatches(table.Name, pkey, sqliteRow, psqlRow) {
          s.log(Green(fmt.Sprintf("✓ row \"%v\" matches", pkeyVal)))
        } else {
          foundMismatch = true
        }
      }
      if count < page_size { break }

      page += 1
    }
  }

  if foundMismatch {
    s.log(Yellow("\n⚠ a discrepancy was found between the rows in the sqlite and postgres tables"))
    s.log(Yellow("  manual review may be required\n"))
  }

  s.log(Green("\n✓ migration complete\n"))

  return nil
}
