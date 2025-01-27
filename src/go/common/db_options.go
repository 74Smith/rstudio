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
	"bufio"
	"fmt"
	"os"
	"strings"

	"github.com/spf13/pflag"
	"golang.org/x/term"
)

const (
	defaultDBProvider = "sqlite"
	defaultDBFile     = "/var/lib/rstudio-server/rstudio.sqlite"
)

type ReadPassValue int

const (
	None ReadPassValue = iota
	FromStdin
	FromPrompt
)

func (r *ReadPassValue) Set(value string) error {
	switch value {
	case "none":
		*r = None
	case "stdin":
		*r = FromStdin
	case "interactive":
		*r = FromPrompt
	default:
		return fmt.Errorf("invalid value %q", value)
	}
	return nil
}

func (r *ReadPassValue) Type() string {
	return "int"
}

func (r *ReadPassValue) String() string {
	switch *r {
	case None:
		return "none"
	case FromStdin:
		return "stdin"
	case FromPrompt:
		return "interactive"
	default:
		return "unknown"
	}
}

// DBOptions holds settings to connect to the Workbench database.
type DBOptions struct {
	Provider      string
	File          string
	Database      string
	Username      string
	ConnectionStr string
	ReadPass      ReadPassValue
	Password      string
}

func NewDBOptions() *DBOptions {
	return &DBOptions{
		Provider:      defaultDBProvider,
		File:          defaultDBFile,
		Username:      "rstudio",
		ConnectionStr: "host=localhost port=5432 dbname=rstudio",
		ReadPass:      None,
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
	if o.ConnectionStr == "" {
		o.ConnectionStr = defaultOpts.ConnectionStr
	}
}

func (o *DBOptions) Copy() *DBOptions {
	return &DBOptions{
		Provider:      o.Provider,
		File:          o.File,
		ConnectionStr: o.ConnectionStr,
		Username:      o.Username,
		Database:      o.Database,
		ReadPass:      o.ReadPass,
		Password:      o.Password,
	}
}

func (o *DBOptions) AddFlags(f *pflag.FlagSet) {
	f.StringVar(&o.Provider, "db-provider", "",
		`The database provider, one of "sqlite" or "postgres"`)
	f.StringVar(&o.File, "sqlite-file", "",
		`SQLite database file, if applicable`)
	f.Var(&o.ReadPass, "db-password", `How to read the database password, one of "none", "stdin", or "interactive"`)
}

func (o *DBOptions) ReadOptionsFromEnv() error {
	connStr := os.Getenv("WORKBENCH_DB_CONNECTION_STRING")
	if connStr != "" {
		o.ConnectionStr = connStr
	}

	connStrMap := ParseKeyValuePairs(o.ConnectionStr)
	if username, ok := connStrMap["user"]; ok {
		o.Username = username
	} else {
		o.ConnectionStr += fmt.Sprintf(" user=%s", o.Username)
	}
	if database, ok := connStrMap["dbname"]; ok {
		o.Database = database
	} else {
		return fmt.Errorf("Database name not found in connection string")
	}

	if o.ReadPass != None {
		pass, err := readPassword(o.ReadPass == FromPrompt)
		if err != nil {
			return err
		}
		o.Password = pass
	}

	return nil
}

func (o *DBOptions) GetConnectionStr() string {
	if o.Password != "" {
		return fmt.Sprintf("%s password='%s'", o.ConnectionStr, o.Password)
	}
	return o.ConnectionStr
}

func ParseKeyValuePairs(input string) map[string]string {
	result := make(map[string]string)
	pairs := strings.Fields(input)
	for _, pair := range pairs {
		parts := strings.SplitN(pair, "=", 2)
		if len(parts) != 2 {
			continue // Skip invalid pairs
		}
		key := strings.TrimSpace(parts[0])
		value := strings.TrimSpace(parts[1])
		value = strings.Trim(value, "'\"")
		if key != "" {
			result[key] = value
		}
	}
	return result
}

func readPassword(interactive bool) (string, error) {
	var pass []byte
	var err error
	if interactive {
		fmt.Print("Enter postgresql database password: ")
		pass, err = term.ReadPassword(0)
		if err != nil {
			return "", fmt.Errorf("Failed to read database password: %w", err)
		}
		return string(pass), nil
	} else {
		reader := bufio.NewReader(os.Stdin)
		pass, err = reader.ReadBytes('\n')
		if err != nil {
			return "", fmt.Errorf("Failed to read database password from stdin: %w", err)
		}
		if err := os.Stdin.Close(); err != nil {
			return "", fmt.Errorf("Failed to close stdin: %w", err)
		}
		// We pad the beginning of the password with 200 bytes of random data
		// when passing it to stdin, so now we need to remove it. This is done
		// so it's harder to show up in straces. See DbMigrateProcessOptions.cpp for the
		// implementation of this.
		pass = pass[200:]
	}
	return strings.TrimSpace(string(pass)), nil
}
