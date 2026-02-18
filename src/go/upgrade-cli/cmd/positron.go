/*
 * positron.go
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
	"fmt"
	"log/slog"

	"github.com/rstudio/rstudio-pro/src/go/upgrade-cli/internal/filevalidator"
	"github.com/urfave/cli/v3"
)

// newPositronCommand creates the positron upgrade subcommand
func newPositronCommand() *cli.Command {
	var (
		versionFlag string
		fileFlag    string
		checkFlag   bool
	)

	return &cli.Command{
		Name:  "positron",
		Usage: "Upgrade Positron to a specified or latest version",
		Description: `Upgrade Positron to a specified version or the latest compatible version.

This command will download and install the specified version of Positron,
backing up the existing installation. The installation will be placed in
the standard location (/usr/lib/rstudio-server/bin/positron-server).

Examples:
  # Upgrade to the latest compatible version
  sudo rstudio-server upgrade positron

  # Upgrade to a specific version
  sudo rstudio-server upgrade positron --version 2026.02.0

  # Upgrade from a local archive file
  sudo rstudio-server upgrade positron --file /path/to/positron.tar.gz

  # Check if an upgrade is available without performing the upgrade
  sudo rstudio-server upgrade positron --check`,
		Flags: []cli.Flag{
			&cli.StringFlag{
				Name:        "version",
				Usage:       "Specific version to install (e.g., 2026.02.0). If not specified, installs the latest compatible version",
				Destination: &versionFlag,
			},
			&cli.StringFlag{
				Name:        "file",
				Aliases:     []string{"f"},
				Usage:       "Path to a local Positron archive file to install instead of downloading",
				Destination: &fileFlag,
			},
			&cli.BoolFlag{
				Name:        "check",
				Usage:       "Check if an upgrade is available without performing the upgrade",
				Destination: &checkFlag,
			},
		},
		Action: func(ctx context.Context, cmd *cli.Command) error {
			// Validate mutually exclusive flags
			flagCount := 0
			if checkFlag {
				flagCount++
			}
			if fileFlag != "" {
				flagCount++
			}
			if versionFlag != "" {
				flagCount++
			}

			if flagCount > 1 {
				return fmt.Errorf("flags --check, --file, and --version are mutually exclusive; please specify only one")
			}

			slog.Info("Positron upgrade command invoked", "component", "positron-upgrade")
			slog.Debug("Parsed flags",
				"component", "positron-upgrade",
				"version", versionFlag,
				"file", fileFlag,
				"check", checkFlag)

			if checkFlag {
				slog.Info("Checking for available Positron upgrades...", "component", "positron-upgrade")
				fmt.Println("Stub: No upgrades available at this time.")
				return nil
			}

			if fileFlag != "" {
				slog.Info("Validating and staging Positron archive from local file",
					"component", "positron-upgrade", "file", fileFlag)

				stagingPath, err := filevalidator.ValidateAndStageFile(fileFlag)
				if err != nil {
					slog.Error("Failed to validate and stage file",
						"component", "positron-upgrade", "file", fileFlag, "error", err)
					return fmt.Errorf("file validation failed: %w", err)
				}

				slog.Info("File validated and staged successfully",
					"component", "positron-upgrade", "originalFile", fileFlag, "stagingPath", stagingPath)
				fmt.Printf("Validated and staged Positron archive: %s\n", stagingPath)
				// TODO: Issue #9829 will handle extraction and installation
				// TODO: Staging directory cleanup will be handled by #9829 after installation
				return nil
			}

			if versionFlag != "" {
				slog.Info("Installing specified Positron version", "component", "positron-upgrade", "version", versionFlag)
				fmt.Printf("Stub: Positron %s installed successfully\n", versionFlag)
			} else {
				slog.Info("Installing latest compatible Positron version", "component", "positron-upgrade")
				fmt.Println("Stub: Latest compatible Positron version installed successfully")
			}

			return nil
		},
	}
}
