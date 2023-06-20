// Copyright 2022 RStudio, PBC

package store

import (
	"fmt"
	"os"

	"github.com/spf13/pflag"
	"gopkg.in/ini.v1"
)

const (
	defaultDBProvider = "sqlite"
	defaultDBDirectory = "/var/lib/rstudio-server"
)

// DBOptions holds settings from Workbench's database.conf file.
type DBOptions struct {
	Provider  string `ini:"provider"`
	Directory string `ini:"directory"`
	Host      string `ini:"host"`
	Port      int	 `ini:"port"`
	Database  string `ini:"database"`
	Username  string `ini:"username"`
	Password  string `ini:"password"`
	URI       string `ini:"connection-uri"`
	// timeout int
	// poolSize int
}

func NewDBOptions() *DBOptions {
	return &DBOptions{
		Provider:  defaultDBProvider,
		Directory: defaultDBDirectory,
		Host:      "localhost",
		Port:      5432,
		Database:  "rstudio",
		Username:  "postgres",
	}
}

func (o *DBOptions) AddFlags(f *pflag.FlagSet) {
	f.StringVar(&o.Provider, "db-provider", "",
		`The database provider for Workbench, one of "sqlite" or "postgres"`)
	f.StringVar(&o.Directory, "db-dir", "",
		`SQLite database directory for Workbench, if applicable`)
	f.StringVar(&o.Password, "db-password", "",
		`PostgreSQL database password for Workbench, if applicable`)
	f.StringVar(&o.URI, "db-uri", "",
		`PostgreSQL connection URI for Workbench, if applicable`)
}

func (o *DBOptions) AddConfigFile(path string) error {
	f, err := os.Open(path)
	if err != nil {
		return err
	}
	cfg, err := ini.Load(f)
	if err != nil {
		return fmt.Errorf("failed to parse config: %w", err)
	}
	in := NewDBOptions()
	if err = cfg.StrictMapTo(in); err != nil {
		return fmt.Errorf("failed to parse config: %w", err)
	}
	// Ensure that flags set in the existing options take precedence.
	o.updateWithDefaults(in)
	return nil
}

// This assumes that AddFlags() has been called and flags parsed.
func (o *DBOptions) updateWithDefaults(in *DBOptions) {
	// When no flag has been set, use the new default.
	if o.Provider == "" {
		o.Provider = in.Provider
	}
	if o.Directory == "" {
		o.Directory = in.Directory
	}
	if o.Password == "" {
		o.Password = in.Password
	}
	if o.URI == "" {
		o.URI = in.URI
	}
	// These are not exposed via flags, so we can update them unilaterally.
	o.Host = in.Host
	o.Port = in.Port
	o.Database = in.Database
	o.Username = in.Username
}
