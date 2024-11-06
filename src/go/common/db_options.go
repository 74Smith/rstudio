/*
* options.go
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

package common

import (
	"os"

	"github.com/spf13/pflag"
)

const (
	defaultDBProvider = "sqlite"
	defaultDBFile     = "/var/lib/rstudio-server/rstudio.sqlite"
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
}

func NewDBOptions() *DBOptions {
	return &DBOptions{
		Provider: defaultDBProvider,
		File:     defaultDBFile,
		Host:     "localhost",
		Port:     5432,
		Database: "rstudio",
		Username: "",
		URI:      "",
	}
}

func (o *DBOptions) Fill() {
	defaultOpts := NewDBOptions()
	if o.Provider == "" {
		o.Provider = defaultOpts.Provider
	}
	if o.File == "" {
		o.File = defaultOpts.File
	}
	if o.Host == "" {
		o.Host = defaultOpts.Host
	}
	if o.Port == 0 {
		o.Port = defaultOpts.Port
	}
	if o.Database == "" {
		o.Database = defaultOpts.Database
	}
	if o.Username == "" {
		o.Username = defaultOpts.Username
	}
}

func (o *DBOptions) Copy() *DBOptions {
	return &DBOptions{
		Provider: o.Provider,
		File:     o.File,
		Host:     o.Host,
		Port:     o.Port,
		Database: o.Database,
		Username: o.Username,
		Password: o.Password,
		URI:      o.URI,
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
	pass := os.Getenv("WORKBENCH_DB_PASSWORD")
	if pass != "" {
		o.Password = pass
	}

	uri := os.Getenv("WORKBENCH_DB_URI")
	if uri != "" {
		o.URI = uri
	}
}
