/*
 * root.go
 *
 * Copyright (C) 2026 by Posit Software, PBC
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
	"context"
	"log/slog"
	"os"

	"github.com/rstudio/rstudio-pro/src/go/slogger"
	"github.com/urfave/cli/v3"
)

// Global flags
var (
	verboseLevel int
)

// NewRootCommand creates the root command for the upgrade CLI
func NewRootCommand() *cli.Command {
	return &cli.Command{
		Name:  "rstudio-server upgrade",
		Usage: "Upgrade Posit Workbench components",
		Description: `Upgrade components of Posit Workbench such as Positron.

Note: sudo must be used to run this command, as it requires administrative privileges.

sudo rstudio-server upgrade [command] [options]`,
		Commands: []*cli.Command{
			newPositronCommand(),
		},
		Flags: []cli.Flag{
			&cli.IntFlag{
				Name:        "verbose",
				Aliases:     []string{"v"},
				Usage:       "Verbosity level (0-2): 0=errors only, 1=info, 2=debug",
				Value:       1,
				Destination: &verboseLevel,
			},
		},
		Before: func(ctx context.Context, cmd *cli.Command) (context.Context, error) {
			// Initialize logger after flags are parsed
			lgr := slogger.New("upgrade-cli", os.Stderr, getLogLevel())
			slog.SetDefault(lgr)
			return ctx, nil
		},
	}
}

// getLogLevel returns the appropriate slog.Level based on verbosity
func getLogLevel() slog.Level {
	switch verboseLevel {
	case 0:
		return slog.LevelError
	case 1:
		return slog.LevelInfo
	case 2:
		return slog.LevelDebug
	default:
		if verboseLevel < 0 {
			return slog.LevelError
		}
		return slog.LevelDebug
	}
}
