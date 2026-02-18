/*
 * validator_test.go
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

package filevalidator

import (
	"archive/tar"
	"compress/gzip"
	"crypto/sha256"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// createValidTarGz creates a valid tar.gz archive in the specified directory for testing.
// Returns the path to the created archive.
func createValidTarGz(t *testing.T, dir string, name string) string {
	t.Helper()

	archivePath := filepath.Join(dir, name)

	// Create the archive file
	file, err := os.Create(archivePath)
	if err != nil {
		t.Fatalf("failed to create test archive file: %v", err)
	}
	defer file.Close()

	// Create gzip writer
	gzipWriter := gzip.NewWriter(file)
	defer gzipWriter.Close()

	// Create tar writer
	tarWriter := tar.NewWriter(gzipWriter)
	defer tarWriter.Close()

	// Add a test file to the archive
	testContent := []byte("test content for positron archive")
	header := &tar.Header{
		Name: "positron-server/bin/positron-server",
		Mode: 0755,
		Size: int64(len(testContent)),
	}

	if err := tarWriter.WriteHeader(header); err != nil {
		t.Fatalf("failed to write tar header: %v", err)
	}

	if _, err := tarWriter.Write(testContent); err != nil {
		t.Fatalf("failed to write tar content: %v", err)
	}

	return archivePath
}

// createPlainTextFile creates a plain text file for testing invalid formats.
func createPlainTextFile(t *testing.T, dir string, name string) string {
	t.Helper()

	filePath := filepath.Join(dir, name)
	content := []byte("This is just a plain text file, not an archive")

	if err := os.WriteFile(filePath, content, 0644); err != nil {
		t.Fatalf("failed to create plain text file: %v", err)
	}

	return filePath
}

// createGzipOnlyFile creates a gzipped file that is not a tar archive.
func createGzipOnlyFile(t *testing.T, dir string, name string) string {
	t.Helper()

	filePath := filepath.Join(dir, name)

	file, err := os.Create(filePath)
	if err != nil {
		t.Fatalf("failed to create gzip-only file: %v", err)
	}
	defer file.Close()

	gzipWriter := gzip.NewWriter(file)
	defer gzipWriter.Close()

	// Write plain text content (not tar)
	content := []byte("This is gzipped but not tar")
	if _, err := gzipWriter.Write(content); err != nil {
		t.Fatalf("failed to write gzip content: %v", err)
	}

	return filePath
}

// createEmptyTarGz creates an empty tar.gz archive.
func createEmptyTarGz(t *testing.T, dir string, name string) string {
	t.Helper()

	archivePath := filepath.Join(dir, name)

	file, err := os.Create(archivePath)
	if err != nil {
		t.Fatalf("failed to create empty archive file: %v", err)
	}
	defer file.Close()

	gzipWriter := gzip.NewWriter(file)
	defer gzipWriter.Close()

	// Create tar writer but don't add any files
	tarWriter := tar.NewWriter(gzipWriter)
	defer tarWriter.Close()

	return archivePath
}

// calculateSHA256 calculates the SHA256 hash of a file.
func calculateSHA256(t *testing.T, path string) string {
	t.Helper()

	file, err := os.Open(path)
	if err != nil {
		t.Fatalf("failed to open file for hashing: %v", err)
	}
	defer file.Close()

	hash := sha256.New()
	if _, err := io.Copy(hash, file); err != nil {
		t.Fatalf("failed to calculate hash: %v", err)
	}

	return fmt.Sprintf("%x", hash.Sum(nil))
}

func TestValidateAndStageFile(t *testing.T) {
	tests := []struct {
		name          string
		setupFile     func(t *testing.T, dir string) string
		expectedError string
	}{
		{
			name: "valid tar.gz archive succeeds",
			setupFile: func(t *testing.T, dir string) string {
				return createValidTarGz(t, dir, "valid.tar.gz")
			},
			expectedError: "",
		},
		{
			name: "nonexistent file returns error",
			setupFile: func(t *testing.T, dir string) string {
				return filepath.Join(dir, "nonexistent.tar.gz")
			},
			expectedError: "file does not exist",
		},
		{
			name: "directory path returns error",
			setupFile: func(t *testing.T, dir string) string {
				subdir := filepath.Join(dir, "testdir")
				if err := os.Mkdir(subdir, 0755); err != nil {
					t.Fatalf("failed to create test directory: %v", err)
				}
				return subdir
			},
			expectedError: "path is a directory",
		},
		{
			name: "plain text file returns error",
			setupFile: func(t *testing.T, dir string) string {
				return createPlainTextFile(t, dir, "plain.txt")
			},
			expectedError: "not a gzip archive",
		},
		{
			name: "gzip file without tar returns error",
			setupFile: func(t *testing.T, dir string) string {
				return createGzipOnlyFile(t, dir, "gzip-only.gz")
			},
			expectedError: "not a valid tar archive",
		},
		{
			name: "empty tar.gz archive returns error",
			setupFile: func(t *testing.T, dir string) string {
				return createEmptyTarGz(t, dir, "empty.tar.gz")
			},
			expectedError: "empty",
		},
	}

	for _, tt := range tests {
		t.Run(tt.name, func(t *testing.T) {
			// Create temp directory for test files
			testDir := t.TempDir()

			// Setup test file
			testFile := tt.setupFile(t, testDir)

			// Run validation
			stagingPath, err := ValidateAndStageFile(testFile)

			// Check error expectation
			if tt.expectedError != "" {
				if err == nil {
					t.Errorf("expected error containing %q, got nil", tt.expectedError)
				} else if !strings.Contains(err.Error(), tt.expectedError) {
					t.Errorf("expected error containing %q, got %q", tt.expectedError, err.Error())
				}
				// Verify no staging path returned on error
				if stagingPath != "" {
					t.Errorf("expected empty staging path on error, got %q", stagingPath)
				}
			} else {
				if err != nil {
					t.Errorf("expected no error, got %v", err)
				}
				// Verify staging path is not empty on success
				if stagingPath == "" {
					t.Error("expected non-empty staging path on success")
				}
			}
		})
	}
}

func TestValidateAndStageFile_StagingDirectory(t *testing.T) {
	// Create a valid test archive
	testDir := t.TempDir()
	sourceFile := createValidTarGz(t, testDir, "test.tar.gz")

	// Stage the file
	stagingPath, err := ValidateAndStageFile(sourceFile)
	if err != nil {
		t.Fatalf("unexpected error: %v", err)
	}

	// Verify staging path follows expected pattern
	// Should be in system temp directory (respects TMPDIR) with upgrade-cli- prefix
	tempDir := os.TempDir()
	if !strings.HasPrefix(stagingPath, tempDir) {
		t.Errorf("staging path should start with system temp directory %q, got %q", tempDir, stagingPath)
	}

	if !strings.Contains(stagingPath, "upgrade-cli-") {
		t.Errorf("staging path should contain upgrade-cli- pattern, got %q", stagingPath)
	}

	if filepath.Base(stagingPath) != "positron-archive.tar.gz" {
		t.Errorf("staging path should end with positron-archive.tar.gz, got %q", stagingPath)
	}

	// Verify staging directory was created
	stagingDir := filepath.Dir(stagingPath)
	if _, err := os.Stat(stagingDir); err != nil {
		t.Errorf("staging directory should exist at %q: %v", stagingDir, err)
	}

	// Verify file was copied to staging directory
	if _, err := os.Stat(stagingPath); err != nil {
		t.Errorf("staged file should exist at %q: %v", stagingPath, err)
	}

	// Clean up
	os.RemoveAll(stagingDir)
}

func TestValidateAndStageFile_ContentIntegrity(t *testing.T) {
	// Create a valid test archive
	testDir := t.TempDir()
	sourceFile := createValidTarGz(t, testDir, "test.tar.gz")

	// Calculate source file hash
	sourceHash := calculateSHA256(t, sourceFile)

	// Stage the file
	stagingPath, err := ValidateAndStageFile(sourceFile)
	if err != nil {
		t.Fatalf("unexpected error: %v", err)
	}

	// Calculate staged file hash
	stagedHash := calculateSHA256(t, stagingPath)

	// Verify hashes match
	if sourceHash != stagedHash {
		t.Errorf("staged file content differs from source\nsource hash: %s\nstaged hash: %s", sourceHash, stagedHash)
	}

	// Clean up
	os.RemoveAll(filepath.Dir(stagingPath))
}

func TestValidateAndStageFile_CustomTMPDIR(t *testing.T) {
	// Create a custom temp directory to use as TMPDIR
	customTempDir := t.TempDir()

	// Set TMPDIR for this test
	t.Setenv("TMPDIR", customTempDir)

	// Create a valid test archive
	testDir := t.TempDir()
	sourceFile := createValidTarGz(t, testDir, "test.tar.gz")

	// Stage the file
	stagingPath, err := ValidateAndStageFile(sourceFile)
	if err != nil {
		t.Fatalf("unexpected error: %v", err)
	}

	// Verify staging path is in the custom TMPDIR
	if !strings.HasPrefix(stagingPath, customTempDir) {
		t.Errorf("staging path should be in custom TMPDIR %q, got %q", customTempDir, stagingPath)
	}

	// Verify upgrade-cli pattern exists
	if !strings.Contains(stagingPath, "upgrade-cli-") {
		t.Errorf("staging path should contain upgrade-cli- pattern, got %q", stagingPath)
	}

	// Verify file was actually created there
	if _, err := os.Stat(stagingPath); err != nil {
		t.Errorf("staged file should exist at %q: %v", stagingPath, err)
	}

	// Clean up
	os.RemoveAll(filepath.Dir(stagingPath))
}

func TestValidateAndStageFile_MultipleStagingOperations(t *testing.T) {
	// Create a valid test archive
	testDir := t.TempDir()
	sourceFile := createValidTarGz(t, testDir, "test.tar.gz")

	// Stage the file multiple times
	stagingPath1, err1 := ValidateAndStageFile(sourceFile)
	if err1 != nil {
		t.Fatalf("unexpected error on first staging: %v", err1)
	}

	stagingPath2, err2 := ValidateAndStageFile(sourceFile)
	if err2 != nil {
		t.Fatalf("unexpected error on second staging: %v", err2)
	}

	// Verify that different staging directories were created
	stagingDir1 := filepath.Dir(stagingPath1)
	stagingDir2 := filepath.Dir(stagingPath2)

	if stagingDir1 == stagingDir2 {
		t.Errorf("expected different staging directories, got same: %q", stagingDir1)
	}

	// Verify both staging files exist
	if _, err := os.Stat(stagingPath1); err != nil {
		t.Errorf("first staged file should exist at %q: %v", stagingPath1, err)
	}
	if _, err := os.Stat(stagingPath2); err != nil {
		t.Errorf("second staged file should exist at %q: %v", stagingPath2, err)
	}

	// Clean up
	os.RemoveAll(stagingDir1)
	os.RemoveAll(stagingDir2)
}

func TestValidateFileSystem(t *testing.T) {
	tests := []struct {
		name          string
		setupPath     func(t *testing.T, dir string) string
		expectedError string
	}{
		{
			name: "valid file succeeds",
			setupPath: func(t *testing.T, dir string) string {
				return createPlainTextFile(t, dir, "valid.txt")
			},
			expectedError: "",
		},
		{
			name: "nonexistent file fails",
			setupPath: func(t *testing.T, dir string) string {
				return filepath.Join(dir, "nonexistent.txt")
			},
			expectedError: "file does not exist",
		},
		{
			name: "directory fails",
			setupPath: func(t *testing.T, dir string) string {
				subdir := filepath.Join(dir, "testdir")
				if err := os.Mkdir(subdir, 0755); err != nil {
					t.Fatalf("failed to create test directory: %v", err)
				}
				return subdir
			},
			expectedError: "path is a directory",
		},
	}

	for _, tt := range tests {
		t.Run(tt.name, func(t *testing.T) {
			testDir := t.TempDir()
			testPath := tt.setupPath(t, testDir)

			err := validateFileSystem(testPath)

			if tt.expectedError != "" {
				if err == nil {
					t.Errorf("expected error containing %q, got nil", tt.expectedError)
				} else if !strings.Contains(err.Error(), tt.expectedError) {
					t.Errorf("expected error containing %q, got %q", tt.expectedError, err.Error())
				}
			} else {
				if err != nil {
					t.Errorf("expected no error, got %v", err)
				}
			}
		})
	}
}

func TestValidateTarGzFormat(t *testing.T) {
	tests := []struct {
		name          string
		setupFile     func(t *testing.T, dir string) string
		expectedError string
	}{
		{
			name: "valid tar.gz succeeds",
			setupFile: func(t *testing.T, dir string) string {
				return createValidTarGz(t, dir, "valid.tar.gz")
			},
			expectedError: "",
		},
		{
			name: "plain text file fails",
			setupFile: func(t *testing.T, dir string) string {
				return createPlainTextFile(t, dir, "plain.txt")
			},
			expectedError: "not a gzip archive",
		},
		{
			name: "gzip without tar fails",
			setupFile: func(t *testing.T, dir string) string {
				return createGzipOnlyFile(t, dir, "gzip-only.gz")
			},
			expectedError: "not a valid tar archive",
		},
		{
			name: "empty tar.gz fails",
			setupFile: func(t *testing.T, dir string) string {
				return createEmptyTarGz(t, dir, "empty.tar.gz")
			},
			expectedError: "empty",
		},
		{
			name: "zero-byte file fails with empty error",
			setupFile: func(t *testing.T, dir string) string {
				emptyPath := filepath.Join(dir, "empty.bin")
				if err := os.WriteFile(emptyPath, []byte{}, 0644); err != nil {
					t.Fatalf("failed to create empty file: %v", err)
				}
				return emptyPath
			},
			expectedError: "file is empty",
		},
		{
			name: "one-byte file fails with too small error",
			setupFile: func(t *testing.T, dir string) string {
				oneBytePath := filepath.Join(dir, "one-byte.bin")
				if err := os.WriteFile(oneBytePath, []byte{0x1f}, 0644); err != nil {
					t.Fatalf("failed to create one-byte file: %v", err)
				}
				return oneBytePath
			},
			expectedError: "too small",
		},
	}

	for _, tt := range tests {
		t.Run(tt.name, func(t *testing.T) {
			testDir := t.TempDir()
			testFile := tt.setupFile(t, testDir)

			err := validateTarGzFormat(testFile)

			if tt.expectedError != "" {
				if err == nil {
					t.Errorf("expected error containing %q, got nil", tt.expectedError)
				} else if !strings.Contains(err.Error(), tt.expectedError) {
					t.Errorf("expected error containing %q, got %q", tt.expectedError, err.Error())
				}
			} else {
				if err != nil {
					t.Errorf("expected no error, got %v", err)
				}
			}
		})
	}
}
