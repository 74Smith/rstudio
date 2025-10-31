/*
 * rpcsend.go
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

package rpcsend

import (
	"encoding/json"
	"fmt"
	"log/slog"
	"os"
	"os/exec"
	"regexp"
	"strings"
)

var rpcsendPaths = []string{
	"rpcsend",
	"bin/rpcsend",
	"/usr/lib/rstudio-server/bin/rpcsend",
}

type RPC struct {
	Method string `json:"method"`
	Params []any  `json:"params"`
}

func findRpcSendPath() (string, error) {
	for _, path := range rpcsendPaths {
		if fileExists(path) {
			return path, nil
		}
	}
	return "", fmt.Errorf("rpcsend binary not found. Make sure RStudio Workbench/Server is installed correctly")
}

func fileExists(path string) bool {
	info, err := os.Stat(path)
	if os.IsNotExist(err) {
		return false
	}
	return !info.IsDir()
}

// Call invokes an RPC method using the rpcsend binary
func Call(endpoint string, params []any, logger *slog.Logger, verboseLevel int) (string, error) {
	rpcsendPath, err := findRpcSendPath()
	if err != nil {
		return "", err
	}

	if params == nil {
		params = []any{}
	}

	paramsJSON, err := json.Marshal(params)
	if err != nil {
		return "", fmt.Errorf("failed to marshal parameters: %w", err)
	}

	logger.Debug("Executing rpcsend", "path", rpcsendPath, "endpoint", endpoint, "params", string(paramsJSON))

	cmd := exec.Command(rpcsendPath, endpoint, string(paramsJSON))
	output, err := cmd.CombinedOutput()

	logger.Debug("Received rpcsend output", "output", string(output))

	if err != nil {
		return "", fmt.Errorf("rpcsend failed: %v\nOutput: %s", err, string(output))
	}

	if strings.Contains(string(output), "ERROR") {
		return "", fmt.Errorf("rpcsend returned error: %s", string(output))
	}

	jsonStr := extractJSONFromOutput(string(output), verboseLevel)

	return jsonStr, nil
}

// Pre-compile regex patterns for better performance
var (
	logLineRegex = regexp.MustCompile(`^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}.\d+Z \[rpcsend\]`)
	infoRegex    = regexp.MustCompile(`^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}.\d+Z \[rpcsend\] INFO`)
	warningRegex = regexp.MustCompile(`^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}.\d+Z \[rpcsend\] WARNING`)
	errorRegex   = regexp.MustCompile(`^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}.\d+Z \[rpcsend\] ERROR`)
)

// extractJSONFromOutput extracts the JSON part from the rpcsend output and filters logs based on verbosity
// For all verbosity levels: Always show WARNING and ERROR logs
// Level 1: Include INFO, WARNING, ERROR logs
// Level 2: Include all log lines (INFO, DEBUG, WARNING, ERROR logs)
func extractJSONFromOutput(output string, verboseLevel int) string {
	if verboseLevel >= 2 {
		// At level 2 or higher, show everything
		return output
	}

	// Process the output line by line for filtering
	lines := strings.Split(output, "\n")
	var resultLines []string

	for _, line := range lines {
		if len(line) == 0 {
			// Skip empty lines
			continue
		}

		if !logLineRegex.MatchString(line) {
			// Always include non-log lines (like JSON)
			resultLines = append(resultLines, line)
			continue
		}

		if warningRegex.MatchString(line) || errorRegex.MatchString(line) {
			// Always include WARNING and ERROR logs, regardless of verbosity level
			resultLines = append(resultLines, line)
			continue
		}

		if infoRegex.MatchString(line) && verboseLevel >= 1 {
			// Include INFO logs only if verbosity level is 1 or higher
			resultLines = append(resultLines, line)
			continue
		}
	}

	// Rejoin the filtered lines
	if len(resultLines) > 0 {
		return strings.Join(resultLines, "\n")
	}

	return output
}
