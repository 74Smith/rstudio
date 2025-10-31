/*
 * root.go
 *
 * Copyright (C) 2025 by Posit Software, PBC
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
	"os"
	"strings"

	"github.com/rstudio/rstudio-pro/src/go/inspection-cli/api"
	"github.com/urfave/cli/v3"
)

// Global flags
var (
	verboseLevel int
)

// NewRootCommand creates the root command for the runtime CLI
func NewRootCommand(version string) *cli.Command {
	return &cli.Command{
		Name:  "inspection-cli",
		Usage: "Manages RStudio Workbench environments",
		Description: `This command-line tool manages runtime environments for RStudio Workbench.

Note: sudo must be used to run this command, as it requires administrative privileges.

sudo rstudio-server runtimes [command] [options]`,
		Version: version,
		Commands: []*cli.Command{
			newAddCommand(),
			newListCommand(),
			newDeleteCommand(),
			newInspectCommand(),
		},
		Flags: []cli.Flag{
			&cli.IntFlag{
				Name:        "verbose",
				Aliases:     []string{"v"},
				Usage:       "Verbosity level (0-2): 0=errors only, 1=info, 2=debug",
				Value:       0,
				Destination: &verboseLevel,
			},
		},
	}
}

func getClient() *api.RuntimeClient {
	return api.NewRuntimeClient(verboseLevel)
}

func handleError(err error) {
	if err != nil {
		errMsg := err.Error()
		parts := strings.SplitN(errMsg, "\n", 2)
		os.Stderr.WriteString("Error: " + parts[0] + "\n")
		if len(parts) > 1 {
			os.Stderr.WriteString("Details: " + parts[1] + "\n")
		}
		os.Exit(1)
	}
}
