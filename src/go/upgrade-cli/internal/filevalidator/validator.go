/*
 * validator.go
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
	"fmt"
	"io"
	"os"
	"path/filepath"
)

const (
	// Gzip magic bytes that identify gzip compressed files
	gzipMagicByte1 = 0x1f
	gzipMagicByte2 = 0x8b
)

// ValidateAndStageFile validates that a file exists, is readable, is a valid tar.gz archive,
// and copies it to a staging directory for subsequent processing.
//
// The function performs validation in progressive layers:
// 1. Filesystem checks (existence, type, permissions)
// 2. Format validation (gzip magic bytes, tar structure)
// 3. Staging (copy to temp directory)
//
// Returns the absolute path to the staged file on success, or an error if validation fails.
// The staging directory is created in the system default temp directory (respects TMPDIR
// environment variable) with pattern "upgrade-cli-*" and will contain a file named
// "positron-archive.tar.gz".
//
// The caller (or downstream processes) is responsible for cleaning up the staging directory.
func ValidateAndStageFile(path string) (string, error) {
	// Validate filesystem properties
	if err := validateFileSystem(path); err != nil {
		return "", err
	}

	// Validate tar.gz format
	if err := validateTarGzFormat(path); err != nil {
		return "", err
	}

	// Stage the file to temp directory
	stagingPath, err := stageTarGzFile(path)
	if err != nil {
		return "", fmt.Errorf("failed to stage file: %w", err)
	}

	return stagingPath, nil
}

// validateFileSystem checks that the file exists, is a regular file, and is readable.
func validateFileSystem(path string) error {
	// Check if file exists and get file info
	fileInfo, err := os.Stat(path)
	if err != nil {
		if os.IsNotExist(err) {
			return fmt.Errorf("file does not exist: %s", path)
		}
		return fmt.Errorf("failed to access file: %w", err)
	}

	// Check if it's a regular file (not a directory or special file)
	if !fileInfo.Mode().IsRegular() {
		if fileInfo.IsDir() {
			return fmt.Errorf("path is a directory, not a file: %s", path)
		}
		return fmt.Errorf("path is not a regular file: %s", path)
	}

	// Check if file is readable by attempting to open it
	file, err := os.Open(path)
	if err != nil {
		if os.IsPermission(err) {
			return fmt.Errorf("permission denied reading file: %s", path)
		}
		return fmt.Errorf("failed to open file: %w", err)
	}
	file.Close()

	return nil
}

// validateTarGzFormat checks that the file is a valid gzip-compressed tar archive.
// It verifies the gzip magic bytes and attempts to read the tar header structure.
func validateTarGzFormat(path string) error {
	file, err := os.Open(path)
	if err != nil {
		return fmt.Errorf("failed to open file for format validation: %w", err)
	}
	defer file.Close()

	// Read first two bytes to check gzip magic bytes
	magicBytes := make([]byte, 2)
	_, err = io.ReadFull(file, magicBytes)
	if err != nil {
		if err == io.EOF {
			return fmt.Errorf("file is empty")
		}
		if err == io.ErrUnexpectedEOF {
			return fmt.Errorf("file is too small to be a valid gzip archive")
		}
		return fmt.Errorf("failed to read file header: %w", err)
	}

	// Verify gzip magic bytes (0x1f 0x8b)
	if magicBytes[0] != gzipMagicByte1 || magicBytes[1] != gzipMagicByte2 {
		return fmt.Errorf("file is not a gzip archive (invalid magic bytes)")
	}

	// Reset file pointer to beginning
	if _, err := file.Seek(0, 0); err != nil {
		return fmt.Errorf("failed to reset file pointer: %w", err)
	}

	// Try to create gzip reader
	gzipReader, err := gzip.NewReader(file)
	if err != nil {
		return fmt.Errorf("file is not a valid gzip archive: %w", err)
	}
	defer gzipReader.Close()

	// Try to read tar header to verify it's a tar archive
	tarReader := tar.NewReader(gzipReader)
	_, err = tarReader.Next()
	if err != nil {
		if err == io.EOF {
			return fmt.Errorf("gzip archive is empty (contains no tar data)")
		}
		return fmt.Errorf("file is not a valid tar archive: %w", err)
	}

	return nil
}

// stageTarGzFile copies the validated tar.gz file to a staging directory.
// The staging directory is created in the system default temp directory,
// which respects the TMPDIR environment variable if set, otherwise uses /tmp.
// Returns the absolute path to the staged file.
func stageTarGzFile(sourcePath string) (string, error) {
	// Create staging directory with unique name
	stagingDir, err := os.MkdirTemp("", "upgrade-cli-*")
	if err != nil {
		return "", fmt.Errorf("failed to create staging directory: %w", err)
	}

	// Construct staging file path
	stagingFilePath := filepath.Join(stagingDir, "positron-archive.tar.gz")

	// Open source file
	sourceFile, err := os.Open(sourcePath)
	if err != nil {
		// Clean up staging directory on error
		os.RemoveAll(stagingDir)
		return "", fmt.Errorf("failed to open source file: %w", err)
	}
	defer sourceFile.Close()

	// Create destination file
	destFile, err := os.Create(stagingFilePath)
	if err != nil {
		// Clean up staging directory on error
		os.RemoveAll(stagingDir)
		return "", fmt.Errorf("failed to create staging file: %w", err)
	}
	defer destFile.Close()

	// Copy file contents
	_, err = io.Copy(destFile, sourceFile)
	if err != nil {
		// Clean up staging directory on error
		os.RemoveAll(stagingDir)
		return "", fmt.Errorf("failed to copy file to staging directory: %w", err)
	}

	// Ensure all data is written to disk
	if err := destFile.Sync(); err != nil {
		// Clean up staging directory on error
		os.RemoveAll(stagingDir)
		return "", fmt.Errorf("failed to sync staging file: %w", err)
	}

	return stagingFilePath, nil
}
