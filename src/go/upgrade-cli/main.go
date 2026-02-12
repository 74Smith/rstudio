/*
 * main.go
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

package main

import (
	"context"
	"fmt"
	"os"

	"github.com/rstudio/rstudio-pro/src/go/upgrade-cli/cmd"
)

func main() {
	// Check if running as root
	if os.Geteuid() != 0 {
		fmt.Fprintln(os.Stderr, "Error: This command must be run as root (with sudo)")
		fmt.Fprintln(os.Stderr, "Usage: sudo rstudio-server upgrade [command] [options]")
		os.Exit(1)
	}

	// Create and run the root command
	rootCmd := cmd.NewRootCommand()
	if err := rootCmd.Run(context.Background(), os.Args); err != nil {
		fmt.Fprintln(os.Stderr, "Error:", err)
		os.Exit(1)
	}
}
