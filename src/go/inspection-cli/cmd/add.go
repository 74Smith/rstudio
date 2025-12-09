/*
 * add.go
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
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"os"
	"strings"

	"github.com/urfave/cli/v3"
)

// newAddCommand creates a new command for adding runtimes
func newAddCommand() *cli.Command {
	var (
		fromFile  string
		fromStdin bool
	)

	return &cli.Command{
		Name:  "add",
		Usage: "Add one or more interpreters",
		Description: `Add one or more interpreters from JSON input.

The JSON must include the following fields:
- clusterName: The name of the cluster
- language: The interpreter language (R or Python)
- displayName: The human-readable name of the interpreter
- source: The source of the interpreter (user or system)
- path: The path to the interpreter
- executable: The executable path for the interpreter

And may optionally include:
- resourceId: The resource identifier of the cluster (optional)

Examples:
  # With resource ID
  sudo rstudio-server interpreters add '[{"clusterName": "test-cluster", "resourceId": "test-resource", "language": "r", "displayName": "Test R Runtime", "source": "user", "path": "/path/to/r/runtime", "executable": "/path/to/r"}]'

  # Without resource ID (omitted entirely)
  sudo rstudio-server interpreters add '[{"clusterName": "test-cluster", "language": "r", "displayName": "Test R Runtime", "source": "user", "path": "/path/to/r/runtime", "executable": "/path/to/r"}]'

  # With file input
  sudo rstudio-server interpreters add --file runtime.json

  # With stdin input
  cat runtime.json | sudo rstudio-server interpreters add --stdin`,
		ArgsUsage: "[json-string]",
		Flags: []cli.Flag{
			&cli.StringFlag{
				Name:        "file",
				Aliases:     []string{"f"},
				Usage:       "Read interpreter JSON from file",
				Destination: &fromFile,
			},
			&cli.BoolFlag{
				Name:        "stdin",
				Usage:       "Read interpreter JSON from standard input",
				Destination: &fromStdin,
			},
		},
		Action: func(ctx context.Context, cmd *cli.Command) error {
			var jsonContent string
			var err error

			// Determine the source of the JSON content
			if fromStdin {
				bytes, err := io.ReadAll(os.Stdin)
				if err != nil {
					return fmt.Errorf("failed to read from stdin: %w", err)
				}
				jsonContent = string(bytes)
			} else if fromFile != "" {
				bytes, err := os.ReadFile(fromFile)
				if err != nil {
					return fmt.Errorf("failed to read file %s: %w", fromFile, err)
				}
				jsonContent = string(bytes)
			} else if len(cmd.Args().Slice()) > 0 {
				jsonContent = cmd.Args().Get(0)
			} else {
				return errors.New("no JSON input provided. Use the --file flag, --stdin flag, or provide the JSON as an argument")
			}

			if !isValidJSON(jsonContent) {
				return errors.New("invalid JSON input")
			}

			client := getClient()
			client.Logger.Debug("Attempting to add runtime from JSON", "json_length", len(jsonContent))

			result, err := client.AddRuntimes(jsonContent)
			if err != nil {
				client.Logger.Error("Failed to add runtime", "error", err)
				return err
			}

			client.Logger.Info("Successfully added runtime")
			fmt.Println(string(result))

			return nil
		},
	}
}

// RuntimeEntry represents a runtime entry for the AddRuntimes API
type RuntimeEntry struct {
	ClusterName string `json:"clusterName"`
	ResourceID  string `json:"resourceId,omitempty"`
	Language    string `json:"language"`
	DisplayName string `json:"displayName"`
	Source      string `json:"source"`
	Path        string `json:"path"`
	Executable  string `json:"executable"`
}

func isValidJSON(input string) bool {
	input = strings.TrimSpace(input)
	if input == "" {
		return false
	}

	var js any
	return json.Unmarshal([]byte(input), &js) == nil
}
