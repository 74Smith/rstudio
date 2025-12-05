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
	"path/filepath"
	"strings"

	"github.com/urfave/cli/v3"
)

// newAddCommand creates a new command for adding runtimes
func newAddCommand() *cli.Command {
	var (
		fromFile       string
		fromPyVersions string
		fromRVersions  string
		fromStdin      bool
		clusterName    string
		resourceID     string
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
  cat runtime.json | sudo rstudio-server interpreters add --stdin

  # With py-versions input
  sudo rstudio-server interpreters add --py-versions /path/to/py-versions.json --cluster Local

  # With r-versions input
  sudo rstudio-server interpreters add --r-versions /path/to/r-versions --cluster Local

  # With resource ID
  sudo rstudio-server interpreters add --r-versions /path/to/r-versions --cluster Local --resource-id compute-cluster-1

Note:
- The --cluster flag is required when using --r-versions or --py-versions.
- The --resource-id flag is optional and can be used to specify a resource identifier for the cluster.`,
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
			&cli.StringFlag{
				Name:        "r-versions",
				Usage:       "Read interpreter JSON from r-versions",
				Destination: &fromRVersions,
			},
			&cli.StringFlag{
				Name:        "py-versions",
				Usage:       "Read interpreter JSON from py-versions",
				Destination: &fromPyVersions,
			},
			&cli.StringFlag{
				Name:        "cluster",
				Usage:       "Specify the cluster name (required when using --r-versions or --py-versions)",
				Destination: &clusterName,
			},
			&cli.StringFlag{
				Name:        "resource-id",
				Usage:       "Specify the resource ID (optional)",
				Destination: &resourceID,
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
			} else if fromRVersions != "" || fromPyVersions != "" {
				// Check if cluster name is provided
				if clusterName == "" {
					return errors.New("--cluster flag is required when using --r-versions or --py-versions")
				}

				if fromRVersions != "" {
					bytes, err := os.ReadFile(fromRVersions)
					if err != nil {
						return fmt.Errorf("failed to read file %s: %w", fromRVersions, err)
					}

					var convertedJSON string
					convertedJSON, err = convertRVersions(bytes, clusterName, resourceID)
					if err != nil {
						return fmt.Errorf("failed to convert r-versions format: %w", err)
					}
					jsonContent = convertedJSON
				} else { // fromPyVersions != ""
					bytes, err := os.ReadFile(fromPyVersions)
					if err != nil {
						return fmt.Errorf("failed to read file %s: %w", fromPyVersions, err)
					}

					var convertedJSON string
					convertedJSON, err = convertPyVersions(bytes, clusterName, resourceID)
					if err != nil {
						return fmt.Errorf("failed to convert py-versions.json format: %w", err)
					}

					jsonContent = convertedJSON
				}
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

// PythonVersionEntry represents an entry in the py-versions.json file
type PythonVersionEntry struct {
	Number string `json:"number"`
	Path   string `json:"path"`
}

// RVersionEnvironment represents the environment variables in an r-versions entry
type RVersionEnvironment struct {
	RHome           string `json:"R_HOME"`
	RShareDir       string `json:"R_SHARE_DIR"`
	RIncludeDir     string `json:"R_INCLUDE_DIR"`
	RDocDir         string `json:"R_DOC_DIR"`
	LdLibraryPath   string `json:"LD_LIBRARY_PATH"`
	VersionLabel    string `json:"RSTUDIO_R_VERSION_LABEL"`
	Module          string `json:"RSTUDIO_R_MODULE"`
	PrelaunchScript string `json:"RSTUDIO_R_PRELAUNCH_SCRIPT"`
	Repo            string `json:"RSTUDIO_R_REPO"`
}

// RVersionEntry represents an entry in the r-versions file
type RVersionEntry struct {
	Number          string              `json:"number"`
	Environment     RVersionEnvironment `json:"environment"`
	Label           string              `json:"label"`
	Module          string              `json:"module"`
	PrelaunchScript string              `json:"prelaunchScript"`
	Repo            string              `json:"repo"`
	Library         string              `json:"library"`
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

// convertPyVersions converts py-versions.json format to runtime JSON format
func convertPyVersions(content []byte, clusterName string, resourceID string) (string, error) {
	var pyVersions []PythonVersionEntry
	if err := json.Unmarshal(content, &pyVersions); err != nil {
		return "", fmt.Errorf("failed to parse py-versions.json: %w", err)
	}

	runtimes := make([]RuntimeEntry, 0, len(pyVersions))
	for _, pyVersion := range pyVersions {
		// For each Python version, create a runtime entry
		runtime := RuntimeEntry{
			ClusterName: clusterName, // Use provided cluster name
			Language:    "python",    // Always Python for py-versions
			DisplayName: fmt.Sprintf("Python %s", pyVersion.Number),
			Source:      "user",                                     // Default source
			Path:        filepath.Dir(filepath.Dir(pyVersion.Path)), // Parent directory of the executable's directory
			Executable:  pyVersion.Path,                             // Path to the Python executable
		}

		// Add resource ID if provided
		if resourceID != "" {
			runtime.ResourceID = resourceID
		}

		runtimes = append(runtimes, runtime)
	}

	// Convert to JSON
	runtimesJSON, err := json.Marshal(runtimes)
	if err != nil {
		return "", fmt.Errorf("failed to create runtime JSON: %w", err)
	}

	return string(runtimesJSON), nil
}

// convertRVersions converts r-versions format to runtime JSON format
func convertRVersions(content []byte, clusterName string, resourceID string) (string, error) {
	var rVersions []RVersionEntry
	if err := json.Unmarshal(content, &rVersions); err != nil {
		return "", fmt.Errorf("failed to parse r-versions: %w", err)
	}

	runtimes := make([]RuntimeEntry, 0, len(rVersions))
	for _, rVersion := range rVersions {
		// For each R version, create a runtime entry
		// We need to find the R executable path based on the R_HOME directory
		rHomePath := rVersion.Environment.RHome
		rBinDir := filepath.Join(filepath.Dir(rHomePath), "bin")
		rExecutable := filepath.Join(rBinDir, "R")

		// Use the label if provided, otherwise use the version number
		displayName := fmt.Sprintf("R %s", rVersion.Number)
		if rVersion.Label != "" {
			displayName = fmt.Sprintf("%s (%s)", displayName, rVersion.Label)
		}

		runtime := RuntimeEntry{
			ClusterName: clusterName, // Use provided cluster name
			Language:    "r",         // Always R for r-versions
			DisplayName: displayName,
			Source:      "user",                  // Default source
			Path:        filepath.Dir(rHomePath), // Parent directory of R_HOME
			Executable:  rExecutable,             // Path to R executable
		}

		// Add resource ID if provided
		if resourceID != "" {
			runtime.ResourceID = resourceID
		}

		runtimes = append(runtimes, runtime)
	}

	// Convert to JSON
	runtimesJSON, err := json.Marshal(runtimes)
	if err != nil {
		return "", fmt.Errorf("failed to create runtime JSON: %w", err)
	}

	return string(runtimesJSON), nil
}

func isValidJSON(input string) bool {
	input = strings.TrimSpace(input)
	if input == "" {
		return false
	}

	var js any
	return json.Unmarshal([]byte(input), &js) == nil
}
