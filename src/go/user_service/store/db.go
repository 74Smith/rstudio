/*
 * db.go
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
	_ "embed"
	"fmt"
	"os"
	"strconv"

	"github.com/imulab/go-scim/pkg/v2/crud"
	"github.com/jackc/pgx/v5/pgconn"
	_ "github.com/jackc/pgx/v5/stdlib"
	"github.com/mattn/go-sqlite3"

	"github.com/rstudio/rstudio-pro/src/go/common"
)

type RetryError struct {
	Err error
}

func (e *RetryError) Error() string {
	return fmt.Sprintf("retry: %s", e.Err.Error())
}

const (
	errCodeNotSerializable = "40001"
)

func translateInsertError(err error) error {
	// An error with code 40001 indicates a serialization failure, which
	// means another transaction was already in progress. We should retry
	// the operation. We also need to check for SQLITE_BUSY_SNAPSHOT, which
	// is the sqlite3 equivalent.
	if pgerr, ok := err.(*pgconn.PgError); ok && pgerr.Code == errCodeNotSerializable {
		return &RetryError{Err: err}
	} else if sqliteErr, ok := err.(sqlite3.Error); ok && sqliteErr.ExtendedCode == sqlite3.ErrBusySnapshot {
		return &RetryError{Err: err}
	}
	return err
}

func getQueryCacheKey(filter string, pgn *crud.Pagination, sort *crud.Sort) string {
	cacheKey := filter
	if pgn != nil {
		cacheKey += strconv.Itoa(pgn.StartIndex) + ":" + strconv.Itoa(pgn.Count)
	}
	if sort != nil {
		cacheKey += sort.By + string(sort.Order)
	}
	return cacheKey
}

type Options struct {
	common.DBOptions
	MkHomeDir bool
}

func NewOptions() *Options {
	return &Options{
		DBOptions: *common.NewDBOptions(),
		MkHomeDir: false,
	}
}

func (o *Options) ReadOptionsFromEnv() error {
	o.MkHomeDir = os.Getenv("WORKBENCH_MKHOMEDIR") == "1"
	return o.DBOptions.ReadOptionsFromEnv()
}

var (
	//go:embed CreateTables.sqlite
	createTablesSqlite string

	//go:embed CreateTables.postgresql
	createTablesPostgres string
)
