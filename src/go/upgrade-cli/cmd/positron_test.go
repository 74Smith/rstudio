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
	"context"
	"strings"
	"testing"
)

func TestPositronMutuallyExclusiveFlags(t *testing.T) {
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
			args:        []string{"positron", "--file", "/path/to/file.tar.gz"},
			expectError: false,
		},
		{
			name:        "only --version - should succeed",
			args:        []string{"positron", "--version", "2026.02.0"},
			expectError: false,
		},
		{
			name:        "--check and --file - should fail",
			args:        []string{"positron", "--check", "--file", "/path/to/file.tar.gz"},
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
			args:        []string{"positron", "--file", "/path/to/file.tar.gz", "--version", "2026.02.0"},
			expectError: true,
			errorMsg:    "mutually exclusive",
		},
		{
			name:        "all three flags - should fail",
			args:        []string{"positron", "--check", "--file", "/path/to/file.tar.gz", "--version", "2026.02.0"},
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
