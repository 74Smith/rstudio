/*
 * options.go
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
	"os"

	"github.com/spf13/pflag"
)

const (
	defaultDBProvider   = "sqlite"
	defaultDBConfigFile = "/var/lib/rstudio-server/rstudio.sqlite"
)

// DBOptions holds settings to connect to the Workbench database.
type DBOptions struct {
	Provider string
	File     string
	Host     string
	Port     int
	Database string
	Username string
	Password string
	URI      string
	// timeout int
	// poolSize int
}

func NewDBOptions() *DBOptions {
	return &DBOptions{
		Provider: defaultDBProvider,
		File:     defaultDBConfigFile,
		Host:     "localhost",
		Port:     5432,
		Database: "rstudio",
		Username: "postgres",
	}
}

func (o *DBOptions) AddFlags(f *pflag.FlagSet) {
	f.StringVar(&o.Provider, "db-provider", "",
		`The database provider, one of "sqlite" or "postgres"`)
	f.StringVar(&o.File, "db-file", "",
		`SQLite database file, if applicable`)
	f.StringVar(&o.Host, "db-host", "",
		`PostgreSQL database host, if applicable`)
	f.IntVar(&o.Port, "db-port", 0,
		`PostgreSQL database port, if applicable`)
	f.StringVar(&o.Database, "db-database", "",
		`PostgreSQL database name, if applicable`)
	f.StringVar(&o.Username, "db-username", "",
		`PostgreSQL database username, if applicable`)
}

func (o *DBOptions) ReadOptionsFromEnv() {
	o.Password = os.Getenv("WORKBENCH_USER_SERVICE_DB_PASS")
	o.URI = os.Getenv("WORKBENCH_USER_SERVICE_DB_URI")
}
