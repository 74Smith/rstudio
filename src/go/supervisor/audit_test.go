package main

import (
	"encoding/json"
	"log/slog"
	"os"
	"path/filepath"
	"testing"

	"github.com/stretchr/testify/assert"
)

// mockCmdRunner is a mock function for the command runner
func mockCmdRunner(command string, args ...string) (string, error) {
	// Mock different command outputs based on the command and args
	if command == "R" {
		if args[1] == "cat(paste(version[['major']], version[['minor']], sep='.'))" {
			return "4.2.1", nil
		} else if args[1] == "data.frame(version=installed.packages()[, 'Version'])" {
			return "                 version\nRcpp            1.0.14\ndplyr           1.1.0\n", nil
		}
	} else if command == "python" {
		if args[0] == "--version" {
			return "Python 3.9.5", nil
		} else if args[1] == "pip" {
			return `[{"name": "numpy", "version": "1.21.0"}, {"name": "pandas", "version": "1.3.0"}]`, nil
		}
	} else if command == "locale" {
		return "LANG=en_US.UTF-8\nLC_ALL=en_US.UTF-8", nil
	}
	return "", nil
}

func TestAuditorWriteEnvironment(t *testing.T) {
	// Create a temporary directory for the test
	tmpDir, err := os.MkdirTemp("", "audit_test")
	assert.NoError(t, err)
	defer os.RemoveAll(tmpDir)

	// Create a test logger
	logger := slog.New(slog.NewTextHandler(os.Stdout, nil))

	// Create test profile
	profile := &LaunchProfile{
		ExecutablePath: "R",
	}

	// Create the auditor with a mock command runner
	aud := &auditor{
		sweepDir:  tmpDir,
		lgr:       logger,
		profile:   profile,
		cmdRunner: mockCmdRunner,
	}

	// Call the function to test
	err = aud.WriteEnvironment()
	assert.NoError(t, err)

	// Check if the file was created
	envSummaryPath := filepath.Join(tmpDir, "environment_summary.json")
	assert.FileExists(t, envSummaryPath)

	// Read the file and verify its contents
	data, err := os.ReadFile(envSummaryPath)
	assert.NoError(t, err)

	var envSummary environmentSummary
	err = json.Unmarshal(data, &envSummary)
	assert.NoError(t, err)

	// Verify the content of the environment summary
	assert.Equal(t, "4.2.1", envSummary.R.Version)
	assert.Len(t, envSummary.R.Packages, 2)
	assert.Equal(t, "Rcpp", envSummary.R.Packages[0].Name)
	assert.Equal(t, "1.0.14", envSummary.R.Packages[0].Version)

	// Test with Python executable
	profile = &LaunchProfile{
		ExecutablePath: "python",
	}

	aud = &auditor{
		sweepDir:  tmpDir,
		lgr:       logger,
		profile:   profile,
		cmdRunner: mockCmdRunner,
	}

	err = aud.WriteEnvironment()
	assert.NoError(t, err)

	// Read the file and verify again
	data, err = os.ReadFile(envSummaryPath)
	assert.NoError(t, err)

	err = json.Unmarshal(data, &envSummary)
	assert.NoError(t, err)

	assert.Equal(t, "Python", envSummary.Python.Version)
	assert.Len(t, envSummary.Python.Packages, 2)
	assert.Equal(t, "numpy", envSummary.Python.Packages[0].Name)
	assert.Equal(t, "1.21.0", envSummary.Python.Packages[0].Version)
}
