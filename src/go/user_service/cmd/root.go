/*
 * root.go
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

package cmd

import (
	"log/slog"

	"github.com/rstudio/rstudio-pro/src/go/user_service/store"
	"github.com/spf13/cobra"
)

func NewRootCommand() *cobra.Command {
	dbOpts := store.NewOptions()
	cmd := &cobra.Command{
		Use:   "workbench-user-serivce",
		Short: "A SCIM v2-compliant user provisioning API for Workbench",
		// Completion support seems a bit premature, so disable it for now.
		CompletionOptions: cobra.CompletionOptions{DisableDefaultCmd: true},
		// TODO: Is this desirable?
		SilenceUsage: true,
		// Generic validation applicable to all subcommands.
		PersistentPreRun: func(c *cobra.Command, args []string) {
			err := dbOpts.ReadOptionsFromEnv()
			if err != nil {
				slog.Error("Failed to read options from environment", "error", err)
			}
		},
	}
	flags := cmd.PersistentFlags()
	dbOpts.AddFlags(flags)
	cmd.AddCommand(NewServeCommand(dbOpts))
	return cmd
}
