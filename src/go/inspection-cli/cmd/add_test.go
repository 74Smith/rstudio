/*
 * add_test.go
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
	"encoding/json"
	"path/filepath"
	"testing"
)

func TestConvertPyVersions(t *testing.T) {
	// Sample py-versions.json content
	pyVersionsJSON := `[
		{
			"number": "3.10.12",
			"path": "/usr/bin/python"
		},
		{
			"number": "3.11.14",
			"path": "/opt/python/3.11/bin/python"
		}
	]`

	// Convert the py-versions.json to runtime JSON using "Local" as cluster name and "test-resource" as resource ID
	convertedJSON, err := convertPyVersions([]byte(pyVersionsJSON), "Local", "test-resource")
	if err != nil {
		t.Fatalf("Failed to convert py-versions.json: %v", err)
	}

	// Parse the converted JSON to verify its structure
	var runtimes []RuntimeEntry
	err = json.Unmarshal([]byte(convertedJSON), &runtimes)
	if err != nil {
		t.Fatalf("Failed to parse converted JSON: %v", err)
	}

	// Verify we have the correct number of entries
	if len(runtimes) != 2 {
		t.Errorf("Expected 2 runtime entries, got %d", len(runtimes))
	}

	// Check the first entry
	if runtimes[0].ClusterName != "Local" {
		t.Errorf("Expected cluster name to be 'Local', got '%s'", runtimes[0].ClusterName)
	}

	if runtimes[0].ResourceID != "test-resource" {
		t.Errorf("Expected resource ID to be 'test-resource', got '%s'", runtimes[0].ResourceID)
	}

	if runtimes[0].Language != "python" {
		t.Errorf("Expected language to be 'python', got '%s'", runtimes[0].Language)
	}

	if runtimes[0].DisplayName != "Python 3.10.12" {
		t.Errorf("Expected display name to be 'Python 3.10.12', got '%s'", runtimes[0].DisplayName)
	}

	if runtimes[0].Executable != "/usr/bin/python" {
		t.Errorf("Expected executable to be '/usr/bin/python', got '%s'", runtimes[0].Executable)
	}

	// Check the second entry
	if runtimes[1].DisplayName != "Python 3.11.14" {
		t.Errorf("Expected display name to be 'Python 3.11.14', got '%s'", runtimes[1].DisplayName)
	}

	if runtimes[1].Executable != "/opt/python/3.11/bin/python" {
		t.Errorf("Expected executable to be '/opt/python/3.11/bin/python', got '%s'", runtimes[1].Executable)
	}
}

func TestConvertRVersions(t *testing.T) {
	// Sample r-versions content
	rVersionsJSON := `[
		{
			"number": "4.3.3",
			"environment": {
				"R_HOME": "/opt/R/4.3.3/lib/R",
				"R_SHARE_DIR": "/opt/R/4.3.3/lib/R/share",
				"R_INCLUDE_DIR": "/opt/R/4.3.3/lib/R/include",
				"R_DOC_DIR": "/opt/R/4.3.3/lib/R/doc",
				"LD_LIBRARY_PATH": "/opt/R/4.3.3/lib/R/lib:/lib:/usr/local/lib:/usr/lib",
				"RSTUDIO_R_VERSION_LABEL": "",
				"RSTUDIO_R_MODULE": "",
				"RSTUDIO_R_PRELAUNCH_SCRIPT": "",
				"RSTUDIO_R_REPO": ""
			},
			"label": "",
			"module": "",
			"prelaunchScript": "",
			"repo": "",
			"library": ""
		},
		{
			"number": "4.2.3",
			"environment": {
				"R_HOME": "/usr/lib/R",
				"R_SHARE_DIR": "/usr/share/R/share",
				"R_INCLUDE_DIR": "/usr/share/R/include",
				"R_DOC_DIR": "/usr/share/R/doc",
				"LD_LIBRARY_PATH": "/usr/lib/R/lib:/lib:/usr/lib",
				"RSTUDIO_R_VERSION_LABEL": "System",
				"RSTUDIO_R_MODULE": "",
				"RSTUDIO_R_PRELAUNCH_SCRIPT": "",
				"RSTUDIO_R_REPO": ""
			},
			"label": "System",
			"module": "",
			"prelaunchScript": "",
			"repo": "",
			"library": ""
		}
	]`

	// Convert the r-versions to runtime JSON using "TestCluster" as cluster name
	convertedJSON, err := convertRVersions([]byte(rVersionsJSON), "TestCluster", "")
	if err != nil {
		t.Fatalf("Failed to convert r-versions: %v", err)
	}

	// Parse the converted JSON to verify its structure
	var runtimes []RuntimeEntry
	err = json.Unmarshal([]byte(convertedJSON), &runtimes)
	if err != nil {
		t.Fatalf("Failed to parse converted JSON: %v", err)
	}

	// Verify we have the correct number of entries
	if len(runtimes) != 2 {
		t.Errorf("Expected 2 runtime entries, got %d", len(runtimes))
	}

	// Check the first entry
	if runtimes[0].ClusterName != "TestCluster" {
		t.Errorf("Expected cluster name to be 'TestCluster', got '%s'", runtimes[0].ClusterName)
	}

	// Check that resource ID is not set since we passed an empty string
	if runtimes[0].ResourceID != "" {
		t.Errorf("Expected resource ID to be empty, got '%s'", runtimes[0].ResourceID)
	}

	if runtimes[0].Language != "r" {
		t.Errorf("Expected language to be 'r', got '%s'", runtimes[0].Language)
	}

	if runtimes[0].DisplayName != "R 4.3.3" {
		t.Errorf("Expected display name to be 'R 4.3.3', got '%s'", runtimes[0].DisplayName)
	}

	expectedExecutable := filepath.Join(filepath.Dir("/opt/R/4.3.3/lib/R"), "bin", "R")
	if runtimes[0].Executable != expectedExecutable {
		t.Errorf("Expected executable to be '%s', got '%s'", expectedExecutable, runtimes[0].Executable)
	}

	// Check the second entry with label
	if runtimes[1].DisplayName != "R 4.2.3 (System)" {
		t.Errorf("Expected display name to be 'R 4.2.3 (System)', got '%s'", runtimes[1].DisplayName)
	}

	// Check that second entry's resource ID is also empty
	if runtimes[1].ResourceID != "" {
		t.Errorf("Expected resource ID to be empty for second entry, got '%s'", runtimes[1].ResourceID)
	}

	expectedSystemExecutable := filepath.Join(filepath.Dir("/usr/lib/R"), "bin", "R")
	if runtimes[1].Executable != expectedSystemExecutable {
		t.Errorf("Expected executable to be '%s', got '%s'", expectedSystemExecutable, runtimes[1].Executable)
	}
}
