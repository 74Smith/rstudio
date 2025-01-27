/*
* prepare.go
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
	"flag"
	"fmt"

	"github.com/rstudio/rstudio-pro/src/go/db_migrate/store"
)

var inputOpts = NewMigrateOptions()

func init() {
	flag.StringVar(&inputOpts.File, "sqlite-file", inputOpts.File, "SQlite source file")
	flag.Var(&inputOpts.ReadPass, "db-password", `How to read the database password, one of "none", "stdin", or "stdin-interactive"`)
	flag.StringVar(&inputOpts.LogFile, "logfile", inputOpts.LogFile, "Path to log file")
}

func Prepare() (options *MigrateOptions, sqlite3 *store.DBState, psql *store.DBState, err error) {
	inputOpts.Fill()
	inputOpts.ReadOptionsFromEnv()

	sqlite3Opts := inputOpts.Copy()
	sqlite3Opts.Provider = "sqlite"

	psqlOpts := inputOpts.Copy()
	psqlOpts.Provider = "postgresql"

	sqlite3, err = store.NewDB(sqlite3Opts)
	if err != nil {
		return nil, nil, nil, err
	}
	err = sqlite3.DB().Ping()
	if err != nil {
		return nil, nil, nil, err
	}

	psql, err = store.NewDB(psqlOpts)
	if err != nil {
		return nil, nil, nil, err
	}
	err = psql.DB().Ping()
	if err != nil {
		return nil, nil, nil, err
	}

	fmt.Printf("%+v\n", inputOpts)

	return inputOpts, sqlite3, psql, err
}
