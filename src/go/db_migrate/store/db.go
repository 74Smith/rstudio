/*
* db.go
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

package store

import (
  "fmt"
  "github.com/jmoiron/sqlx"
  _ "github.com/jackc/pgx/v5/stdlib"
  _ "github.com/mattn/go-sqlite3"

  "github.com/rstudio/rstudio-pro/src/go/common"
)

type DBState struct {
  db                 *sqlx.DB
  provider           string
  username           string
}

func NewDB(o *common.DBOptions) (*DBState, error) {
  var err error
  var conn *sqlx.DB
  store := &DBState{}
  switch o.Provider {
  case "memory":
    o.Provider = "sqlite"
    conn, err = sqlx.Open("sqlite3", ":memory:")
  case "sqlite":
    conn, err = sqlx.Open("sqlite3", o.File)
  case "postgresql":
    connStr := o.URI
    if connStr == "" {
      connStr = fmt.Sprintf("host='%s' dbname='%s' user='%s' password='%s'",
      o.Host, o.Database, o.Username, o.Password)
      if o.Port != 0 {
        connStr += fmt.Sprintf(" port='%d'", o.Port)
      }
    }
    conn, err = sqlx.Open("pgx", connStr)

  default:
    return nil, fmt.Errorf("unsupported database provider: '%s'",
    o.Provider)
  }
  if err != nil {
    return nil, err
  }
  store.db = conn
  store.provider = o.Provider
  store.username = o.Username

  return store, nil
}

// Raw returns a pointer to the underlying SQL database.
func (s *DBState) DB() *sqlx.DB {
  return s.db
}
