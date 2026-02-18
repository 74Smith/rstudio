/*
 * positron_test.go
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
	"archive/tar"
	"compress/gzip"
	"context"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// createTestTarGz creates a valid tar.gz archive for integration testing.
func createTestTarGz(t *testing.T, dir string, name string) string {
	t.Helper()

	archivePath := filepath.Join(dir, name)

	file, err := os.Create(archivePath)
	if err != nil {
		t.Fatalf("failed to create test archive: %v", err)
	}
	defer file.Close()

	gzipWriter := gzip.NewWriter(file)
	defer gzipWriter.Close()

	tarWriter := tar.NewWriter(gzipWriter)
	defer tarWriter.Close()

	// Add a test file
	content := []byte("test positron binary")
	header := &tar.Header{
		Name: "positron-server/bin/positron-server",
		Mode: 0755,
		Size: int64(len(content)),
	}

	if err := tarWriter.WriteHeader(header); err != nil {
		t.Fatalf("failed to write tar header: %v", err)
	}

	if _, err := tarWriter.Write(content); err != nil {
		t.Fatalf("failed to write tar content: %v", err)
	}

	return archivePath
}

func TestPositronMutuallyExclusiveFlags(t *testing.T) {
	// Create a valid test file for --file flag tests
	testDir := t.TempDir()
	validFile := createTestTarGz(t, testDir, "test.tar.gz")

	// Ensure staging happens in test-controlled temp directory
	t.Setenv("TMPDIR", t.TempDir())

	tests := []struct {
		name        string
		args        []string
		expectError bool
		errorMsg    string
	}{
		{
			name:        "no flags - should succeed",
			args:        []string{"positron"},
			expectError: false,
		},
		{
			name:        "only --check - should succeed",
			args:        []string{"positron", "--check"},
			expectError: false,
		},
		{
			name:        "only --file - should succeed",
			args:        []string{"positron", "--file", validFile},
			expectError: false,
		},
		{
			name:        "only --version - should succeed",
			args:        []string{"positron", "--version", "2026.02.0"},
			expectError: false,
		},
		{
			name:        "--check and --file - should fail",
			args:        []string{"positron", "--check", "--file", validFile},
			expectError: true,
			errorMsg:    "mutually exclusive",
		},
		{
			name:        "--check and --version - should fail",
			args:        []string{"positron", "--check", "--version", "2026.02.0"},
			expectError: true,
			errorMsg:    "mutually exclusive",
		},
		{
			name:        "--file and --version - should fail",
			args:        []string{"positron", "--file", validFile, "--version", "2026.02.0"},
			expectError: true,
			errorMsg:    "mutually exclusive",
		},
		{
			name:        "all three flags - should fail",
			args:        []string{"positron", "--check", "--file", validFile, "--version", "2026.02.0"},
			expectError: true,
			errorMsg:    "mutually exclusive",
		},
	}

	for _, tt := range tests {
		t.Run(tt.name, func(t *testing.T) {
			// Create a test command with positron subcommand
			rootCmd := NewRootCommand()

			// Run the command with test args
			err := rootCmd.Run(context.Background(), append([]string{"upgrade-cli"}, tt.args...))

			if tt.expectError {
				if err == nil {
					t.Errorf("expected error containing %q, got nil", tt.errorMsg)
				} else if !strings.Contains(err.Error(), tt.errorMsg) {
					t.Errorf("expected error containing %q, got %q", tt.errorMsg, err.Error())
				}
			} else {
				if err != nil {
					t.Errorf("expected no error, got %v", err)
				}
			}
		})
	}
}

func TestPositronFileValidationAndStaging(t *testing.T) {
	tests := []struct {
		name          string
		setupFile     func(t *testing.T, dir string) string
		expectError   bool
		errorContains string
	}{
		{
			name: "valid file succeeds and stages",
			setupFile: func(t *testing.T, dir string) string {
				return createTestTarGz(t, dir, "valid.tar.gz")
			},
			expectError: false,
		},
		{
			name: "nonexistent file fails",
			setupFile: func(t *testing.T, dir string) string {
				return filepath.Join(dir, "nonexistent.tar.gz")
			},
			expectError:   true,
			errorContains: "file does not exist",
		},
		{
			name: "invalid format fails",
			setupFile: func(t *testing.T, dir string) string {
				invalidPath := filepath.Join(dir, "invalid.txt")
				if err := os.WriteFile(invalidPath, []byte("not a tar.gz"), 0644); err != nil {
					t.Fatalf("failed to create invalid file: %v", err)
				}
				return invalidPath
			},
			expectError:   true,
			errorContains: "not a gzip archive",
		},
	}

	for _, tt := range tests {
		t.Run(tt.name, func(t *testing.T) {
			testDir := t.TempDir()
			testFile := tt.setupFile(t, testDir)

			// Ensure staging happens in test-controlled temp directory
			t.Setenv("TMPDIR", t.TempDir())

			// Run the CLI command
			rootCmd := NewRootCommand()
			err := rootCmd.Run(context.Background(), []string{"upgrade-cli", "positron", "--file", testFile})

			if tt.expectError {
				if err == nil {
					t.Errorf("expected error containing %q, got nil", tt.errorContains)
				} else if !strings.Contains(err.Error(), tt.errorContains) {
					t.Errorf("expected error containing %q, got %q", tt.errorContains, err.Error())
				}
			} else {
				if err != nil {
					t.Errorf("expected no error, got %v", err)
				}
			}
		})
	}
}
