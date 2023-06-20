// Copyright 2022 RStudio, PBC

package cmd

import (
	"log"

	"github.com/rstudio/rstudio-pro/src/go/user_service/store"
	"github.com/spf13/cobra"
)

const (
	defaultDBConfigFile = "/etc/rstudio/database.conf"
	// defaultKeyFile      = "/var/lib/rstudio-server/secure-cookie-key"
)

func NewRootCommand() *cobra.Command {
	var dbConfigFile string
	// var keyFile string
	dbOpts := store.NewDBOptions()
	cmd := &cobra.Command{
		Use:   "workbench-user-serivce",
		Short: "A SCIM v2-compliant user provisioning API for Workbench",
		// Completion support seems a bit premature, so disable it for now.
		CompletionOptions: cobra.CompletionOptions{DisableDefaultCmd: true},
		// TODO: Is this desirable?
		SilenceUsage: true,
		// Generic validation applicable to all subcommands.
		PersistentPreRunE: func(c *cobra.Command, args []string) error {
			// Use the database.conf file, if present. This will only
			// generate an error if the user sets a custom path, because we
			// can operate just fine without a configuration file.
			err := dbOpts.AddConfigFile(dbConfigFile)
			if err != nil && dbConfigFile == defaultDBConfigFile {
				// TODO: Use a real structure logging package.
				log.Printf("WARN msg=\"can't read database config file: %v\"", err)
				err = nil
			}
			if err != nil {
				// logger.Fatal("can't read database config file",
				// 	zap.String("file", dbConfigFile),
				// 	zap.Error(err))
				return err
			}
			return nil
		},
	}
	flags := cmd.PersistentFlags()
	flags.StringVarP(&dbConfigFile, "db-config-file", "c", defaultDBConfigFile,
		"Configuration file for Workbench's database")
	// TODO: Support for decrypting encryped passwords via rskey/workbench.
	// f.StringVar(&keyFile, "keyfile", defaultKeyFile,
	// 	"Secret key file for decrypting encrypted passwords")
	dbOpts.AddFlags(flags)
	cmd.AddCommand(NewServeCommand(dbOpts))
	return cmd
}
