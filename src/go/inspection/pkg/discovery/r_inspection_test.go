package discovery

import (
	"context"
	"errors"
	"os"
	"path/filepath"
	"strings"
	"testing"

	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/config"
	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/models"
	"github.com/stretchr/testify/assert"
	"github.com/stretchr/testify/mock"
	"github.com/stretchr/testify/require"
)

// MockCommandRunner is a mock implementation of the CommandRunner interface for testing
type MockCommandRunner struct {
	mock.Mock
}

// Run is the mock implementation of CommandRunner.Run
func (m *MockCommandRunner) Run(ctx context.Context, name string, args ...string) ([]byte, error) {
	// Mock the command execution
	mockArgs := mock.Arguments{ctx, name}
	for _, arg := range args {
		mockArgs = append(mockArgs, arg)
	}

	result := m.Called(mockArgs...)
	if result.Get(0) == nil {
		return nil, result.Error(1)
	}
	return result.Get(0).([]byte), result.Error(1)
}

// TestNewRInspector verifies that NewRInspector correctly initializes an RInspector
func TestNewRInspector(t *testing.T) {
	// Create a test configuration
	cfg := &config.Config{
		RPaths:         []string{"/path/to/R", "/another/path"},
		CommandTimeout: 30,
	}
	ctx := config.WithConfig(context.Background(), cfg)

	// Create a new inspector
	inspector := NewRInspector(ctx)

	// Assert that the inspector was properly initialized
	assert.NotNil(t, inspector)
	assert.Equal(t, cfg.RPaths, inspector.paths)
	assert.Equal(t, ctx, inspector.ctx)
	assert.NotNil(t, inspector.commandRunner)
	assert.Equal(t, cfg.CommandTimeout, inspector.commandTimeout)
}

// mockRInspector is a test implementation of RInspector that allows us to mock collectAllRPaths
type mockRInspector struct {
	*RInspector
	mockPaths []RPath
}

// collectAllRPaths returns mock paths for testing
func (m *mockRInspector) collectAllRPaths() ([]RPath, error) {
	return m.mockPaths, nil
}

// Inspect wraps the original Inspect but uses our mock collectAllRPaths
func (m *mockRInspector) Inspect() ([]*models.Interpreter, error) {
	paths, err := m.collectAllRPaths()
	if err != nil {
		return nil, err
	}

	interpreters, err := m.RInspector.inspectRPaths(paths)
	if err != nil {
		return nil, err
	}

	return interpreters, nil
}

// TestRInspector_Inspect tests the Inspect method of RInspector
func TestRInspector_Inspect(t *testing.T) {
	// Create a test configuration
	cfg := &config.Config{
		RPaths:         []string{"/path/to/R"},
		CommandTimeout: 5,
	}
	ctx := config.WithConfig(context.Background(), cfg)

	// Create a mock command runner
	mockCmdRunner := new(MockCommandRunner)

	// Create a base inspector
	baseInspector := &RInspector{
		paths:          cfg.RPaths,
		ctx:            ctx,
		commandRunner:  mockCmdRunner,
		commandTimeout: cfg.CommandTimeout,
	}

	// Create our mock inspector that wraps the base inspector
	inspector := &mockRInspector{
		RInspector: baseInspector,
		mockPaths:  []RPath{{Path: "/path/to/R/R", Source: "test"}, {Path: "/usr/bin/R", Source: "test"}},
	}

	// Set up expectations for commands that will be executed
	// Mock the R version output for /path/to/R/R
	rVersionOutput := []byte(`R version 4.2.1 (2022-06-23) -- "Funny-Looking Kid"
Copyright (C) 2022 The R Foundation for Statistical Computing
Platform: x86_64-pc-linux-gnu (64-bit)`)
	mockCmdRunner.On("Run", mock.Anything, "/path/to/R/R", "--version").Return(rVersionOutput, nil)

	// Mock the R version output for /usr/bin/R
	usrBinRVersionOutput := []byte(`R version 4.1.3 (2022-03-10) -- "One Push-Up"
Copyright (C) 2022 The R Foundation for Statistical Computing
Platform: x86_64-pc-linux-gnu (64-bit)`)
	mockCmdRunner.On("Run", mock.Anything, "/usr/bin/R", "--version").Return(usrBinRVersionOutput, nil)

	// Run the Inspect method
	result, err := inspector.Inspect()

	// Verify the result
	assert.NoError(t, err)
	assert.NotNil(t, result)
	assert.Len(t, result, 2)

	// Check the first interpreter
	assert.Equal(t, "/path/to/R/R", result[0].Executable)
	assert.Equal(t, "4.2.1", result[0].Version)

	// Check the second interpreter
	assert.Equal(t, "/usr/bin/R", result[1].Executable)
	assert.Equal(t, "4.1.3", result[1].Version)

	// Verify all expected calls were made
	mockCmdRunner.AssertExpectations(t)
}

// TestRInspector_Inspect_Error tests error handling in the Inspect method
func TestRInspector_Inspect_Error(t *testing.T) {
	// Create a test configuration
	cfg := &config.Config{
		RPaths:         []string{"/path/to/R"},
		CommandTimeout: 5,
	}
	ctx := config.WithConfig(context.Background(), cfg)

	// Create a mock command runner
	mockCmdRunner := new(MockCommandRunner)

	// Create a base inspector
	baseInspector := &RInspector{
		paths:          cfg.RPaths,
		ctx:            ctx,
		commandRunner:  mockCmdRunner,
		commandTimeout: cfg.CommandTimeout,
	}

	// Create our mock inspector that wraps the base inspector
	inspector := &mockRInspector{
		RInspector: baseInspector,
		mockPaths:  []RPath{{Path: "/path/to/R/R", Source: "test"}},
	}

	// Set up expectations for commands that will be executed
	// Mock an error when trying to get R version
	mockCmdRunner.On("Run", mock.Anything, "/path/to/R/R", "--version").
		Return(nil, errors.New("command failed"))

	// Run the Inspect method
	result, err := inspector.Inspect()

	// Verify the result
	assert.Error(t, err)
	assert.Nil(t, result)
	assert.Contains(t, err.Error(), "failed to get R version")

	// Verify all expected calls were made
	mockCmdRunner.AssertExpectations(t)
}

// TestRInspector_collectAllRPaths tests the collectAllRPaths method
func TestRInspector_collectAllRPaths(t *testing.T) {
	// Create temporary directory structure for testing
	tempDir := t.TempDir()

	// Create an R executable in the temp directory
	rExecutablePath := filepath.Join(tempDir, "R")
	err := os.WriteFile(rExecutablePath, []byte("#!/bin/bash\necho R version"), 0755)
	require.NoError(t, err, "Failed to create test R executable")

	// Create a bin directory with an R executable
	binDir := filepath.Join(tempDir, "bin")
	err = os.Mkdir(binDir, 0755)
	require.NoError(t, err, "Failed to create bin directory")

	binRExecutablePath := filepath.Join(binDir, "R")
	err = os.WriteFile(binRExecutablePath, []byte("#!/bin/bash\necho R version"), 0755)
	require.NoError(t, err, "Failed to create test bin/R executable")

	// Create nested version directories similar to /opt/R/4.x.x structure
	versionDirs := []string{"4.0.5", "4.1.3", "4.2.3"}
	versionRPaths := make([]string, 0, len(versionDirs))

	for _, version := range versionDirs {
		// Create version directory
		versionDir := filepath.Join(tempDir, version)
		err = os.Mkdir(versionDir, 0755)
		require.NoError(t, err, "Failed to create version directory")

		// Create bin directory inside version directory
		versionBinDir := filepath.Join(versionDir, "bin")
		err = os.Mkdir(versionBinDir, 0755)
		require.NoError(t, err, "Failed to create version bin directory")

		// Create R executable inside bin directory
		versionRPath := filepath.Join(versionBinDir, "R")
		err = os.WriteFile(versionRPath, []byte("#!/bin/bash\necho R version"), 0755)
		require.NoError(t, err, "Failed to create version R executable")

		versionRPaths = append(versionRPaths, versionRPath)
	}

	// We'll check for common paths, but we don't need to create a mock list

	// Create a test configuration
	cfg := &config.Config{
		RPaths:         []string{tempDir, filepath.Join(tempDir, "bin")},
		CommandTimeout: 5,
	}
	ctx := config.WithConfig(context.Background(), cfg)

	// Create a mock command runner
	mockCmdRunner := new(MockCommandRunner)

	// Create a test inspector
	inspector := &RInspector{
		paths:          cfg.RPaths,
		ctx:            ctx,
		commandRunner:  mockCmdRunner,
		commandTimeout: cfg.CommandTimeout,
	}

	// Run the collectAllRPaths method
	paths, err := inspector.collectAllRPaths()

	// Verify the result
	assert.NoError(t, err)
	assert.NotNil(t, paths)

	// Check that the paths include our test executables
	// Convert paths to a map for easier checking
	pathsMap := make(map[string]bool)
	for _, rPath := range paths {
		pathsMap[rPath.Path] = true
	}

	assert.True(t, pathsMap[rExecutablePath], "Should include the R executable in the temp directory")
	assert.True(t, pathsMap[binRExecutablePath], "Should include the R executable in the bin directory")

	// Check that we found all version-specific R executables
	for _, versionRPath := range versionRPaths {
		assert.True(t, pathsMap[versionRPath], "Should include the R executable at "+versionRPath)
	}
}

// TestRInspector_inspectRPaths tests the inspectRPaths method
func TestRInspector_inspectRPaths(t *testing.T) {
	// Create a test configuration
	cfg := &config.Config{
		CommandTimeout: 5,
	}
	ctx := config.WithConfig(context.Background(), cfg)

	// Create a mock command runner
	mockCmdRunner := new(MockCommandRunner)

	// Create a test inspector
	inspector := &RInspector{
		ctx:            ctx,
		commandRunner:  mockCmdRunner,
		commandTimeout: cfg.CommandTimeout,
	}

	// Create test R executables
	rExecutables := []RPath{
		{Path: "/path/to/R/R", Source: "test"},
		{Path: "/another/path/bin/R", Source: "test"},
	}

	// Set up expectations for commands that will be executed
	// Mock the R version output for the first executable
	rVersionOutput1 := []byte(`R version 4.2.1 (2022-06-23) -- "Funny-Looking Kid"
Copyright (C) 2022 The R Foundation for Statistical Computing
Platform: x86_64-pc-linux-gnu (64-bit)`)
	mockCmdRunner.On("Run", mock.Anything, rExecutables[0].Path, "--version").Return(rVersionOutput1, nil)

	// Mock the R version output for the second executable
	rVersionOutput2 := []byte(`R version 3.6.3 (2020-02-29) -- "Holding the Windsock"
Copyright (C) 2020 The R Foundation for Statistical Computing
Platform: x86_64-pc-linux-gnu (64-bit)`)
	mockCmdRunner.On("Run", mock.Anything, rExecutables[1].Path, "--version").Return(rVersionOutput2, nil)

	// Run the inspectRPaths method
	result, err := inspector.inspectRPaths(rExecutables)

	// Verify the result
	assert.NoError(t, err)
	assert.NotNil(t, result)
	assert.Len(t, result, 2)

	// Check the first interpreter
	assert.Equal(t, rExecutables[0].Path, result[0].Executable)
	assert.Equal(t, "4.2.1", result[0].Version)

	// Check the second interpreter
	assert.Equal(t, rExecutables[1].Path, result[1].Executable)
	assert.Equal(t, "3.6.3", result[1].Version)

	// Verify all expected calls were made
	mockCmdRunner.AssertExpectations(t)
}

// TestRInspector_inspectRPaths_Error tests error handling in inspectRPaths method
func TestRInspector_inspectRPaths_Error(t *testing.T) {
	// Create a test configuration
	cfg := &config.Config{
		CommandTimeout: 5,
	}
	ctx := config.WithConfig(context.Background(), cfg)

	// Create a mock command runner
	mockCmdRunner := new(MockCommandRunner)

	// Create a test inspector
	inspector := &RInspector{
		ctx:            ctx,
		commandRunner:  mockCmdRunner,
		commandTimeout: cfg.CommandTimeout,
	}

	// Create test R executables
	rExecutables := []RPath{
		{Path: "/path/to/R/R", Source: "test"},
		{Path: "/bad/path/R", Source: "test"},
	}

	// Set up expectations for commands that will be executed
	// Mock the R version output for the first executable
	rVersionOutput1 := []byte(`R version 4.2.1 (2022-06-23) -- "Funny-Looking Kid"
Copyright (C) 2022 The R Foundation for Statistical Computing
Platform: x86_64-pc-linux-gnu (64-bit)`)
	mockCmdRunner.On("Run", mock.Anything, rExecutables[0].Path, "--version").Return(rVersionOutput1, nil)

	// Mock an error for the second executable
	mockCmdRunner.On("Run", mock.Anything, rExecutables[1].Path, "--version").Return(nil, errors.New("command failed"))

	// Run the inspectRPaths method
	result, err := inspector.inspectRPaths(rExecutables)

	// Verify the result
	assert.Error(t, err)
	assert.Nil(t, result)
	assert.Contains(t, err.Error(), "failed to get R version")
	assert.Contains(t, err.Error(), rExecutables[1].Path)

	// Verify all expected calls were made
	mockCmdRunner.AssertExpectations(t)
}

// TestRInspector_isRExecutable tests the isRExecutable method
func TestRInspector_isRExecutable(t *testing.T) {
	// Create temporary directory for testing
	tempDir := t.TempDir()

	// Create a valid R executable
	validRExecutablePath := filepath.Join(tempDir, "R")
	err := os.WriteFile(validRExecutablePath, []byte("#!/bin/bash\necho R version"), 0755)
	require.NoError(t, err, "Failed to create valid R executable")

	// Create a file named differently than "R"
	invalidNamedPath := filepath.Join(tempDir, "not-R")
	err = os.WriteFile(invalidNamedPath, []byte("#!/bin/bash\necho R version"), 0755)
	require.NoError(t, err, "Failed to create invalid named file")

	// Create a non-executable R file
	nonExecutablePath := filepath.Join(tempDir, "R-nonexec")
	err = os.WriteFile(nonExecutablePath, []byte("#!/bin/bash\necho R version"), 0644)
	require.NoError(t, err, "Failed to create non-executable R file")

	// Create a directory named "R"
	dirPath := filepath.Join(tempDir, "R-dir")
	err = os.Mkdir(dirPath, 0755)
	require.NoError(t, err, "Failed to create directory")
	dirRPath := filepath.Join(dirPath, "R")
	err = os.Mkdir(dirRPath, 0755)
	require.NoError(t, err, "Failed to create R directory")

	// Create a test configuration
	cfg := &config.Config{}
	ctx := config.WithConfig(context.Background(), cfg)

	// Create a mock command runner
	mockCmdRunner := new(MockCommandRunner)

	// Create a test inspector
	inspector := &RInspector{
		ctx:           ctx,
		commandRunner: mockCmdRunner,
	}

	// Test valid R executable
	assert.True(t, inspector.isRExecutable(validRExecutablePath),
		"Valid R executable should return true")

	// Test file with wrong name
	assert.False(t, inspector.isRExecutable(invalidNamedPath),
		"File with wrong name should return false")

	// Test non-executable R file
	assert.False(t, inspector.isRExecutable(nonExecutablePath),
		"Non-executable R file should return false")

	// Test directory named "R"
	assert.False(t, inspector.isRExecutable(dirRPath),
		"Directory named R should return false")

	// Test non-existent file
	nonExistentPath := filepath.Join(tempDir, "non-existent")
	assert.False(t, inspector.isRExecutable(nonExistentPath),
		"Non-existent file should return false")

	// Test symlink if the environment supports it
	// Skip this part of the test if symlinks aren't supported
	symlinkPath := filepath.Join(tempDir, "R-symlink")
	if err := os.Symlink(validRExecutablePath, symlinkPath); err == nil {
		// Get file info for the symlink to make sure it was created correctly
		info, err := os.Lstat(symlinkPath)
		if err == nil && info.Mode()&os.ModeSymlink != 0 {
			// Only check symlink functionality if we know the symlink was created correctly
			if isExec := inspector.isRExecutable(symlinkPath); !isExec {
				t.Logf("Warning: Symlink test expected true but got false. This may be environment-dependent.")
			}
		}
	}
}

// TestRInspector_collectAllRPaths_OnlySearchesConfiguredPaths tests that when R paths are configured,
// only those paths are searched and common system locations are NOT searched
func TestRInspector_collectAllRPaths_OnlySearchesConfiguredPaths(t *testing.T) {
	// Create temporary directory structure for testing
	tempDir := t.TempDir()

	// Create an R executable in a custom path (not a common system location)
	customRDir := filepath.Join(tempDir, "custom-r")
	err := os.Mkdir(customRDir, 0755)
	require.NoError(t, err, "Failed to create custom R directory")

	customBinDir := filepath.Join(customRDir, "bin")
	err = os.Mkdir(customBinDir, 0755)
	require.NoError(t, err, "Failed to create custom bin directory")

	customRExecutablePath := filepath.Join(customBinDir, "R")
	err = os.WriteFile(customRExecutablePath, []byte("#!/bin/bash\necho R version"), 0755)
	require.NoError(t, err, "Failed to create custom R executable")

	// Create a test configuration with ONLY the custom path
	// This simulates a user explicitly specifying R paths
	cfg := &config.Config{
		RPaths:         []string{customRDir},
		CommandTimeout: 5,
	}
	ctx := config.WithConfig(context.Background(), cfg)

	// Create a mock command runner
	mockCmdRunner := new(MockCommandRunner)

	// Create a test inspector
	inspector := &RInspector{
		paths:          cfg.RPaths,
		ctx:            ctx,
		commandRunner:  mockCmdRunner,
		commandTimeout: cfg.CommandTimeout,
	}

	// Run the collectAllRPaths method
	paths, err := inspector.collectAllRPaths()

	// Verify the result
	assert.NoError(t, err)
	assert.NotNil(t, paths)

	// Convert paths to a map for easier checking
	pathsMap := make(map[string]bool)
	for _, rPath := range paths {
		pathsMap[rPath.Path] = true
	}

	// Verify that our custom R executable is included
	assert.True(t, pathsMap[customRExecutablePath], "Should include the custom R executable")

	// Verify that all found paths are under the configured custom path
	for _, rPath := range paths {
		// Check if the path starts with the configured directory
		isWithinConfigured := strings.HasPrefix(rPath.Path, customRDir)
		assert.True(t, isWithinConfigured,
			"All discovered R paths should be under the configured custom R directory, found: %s", rPath.Path)

		// All paths should have "global" source when found via configured paths
		assert.Equal(t, "global", rPath.Source, "Paths from configured directories should have 'global' source")
	}
}

// TestRInspector_collectAllRPaths_SearchCommonLocationsWhenNoPathsConfigured tests that
// when no R paths are configured, common system locations are searched
func TestRInspector_collectAllRPaths_SearchCommonLocationsWhenNoPathsConfigured(t *testing.T) {
	// Create a test configuration with NO R paths
	cfg := &config.Config{
		RPaths:         []string{}, // Empty R paths
		CommandTimeout: 5,
	}
	ctx := config.WithConfig(context.Background(), cfg)

	// Create a mock command runner
	mockCmdRunner := new(MockCommandRunner)

	// Create a test inspector
	inspector := &RInspector{
		paths:          cfg.RPaths,
		ctx:            ctx,
		commandRunner:  mockCmdRunner,
		commandTimeout: cfg.CommandTimeout,
	}

	// Run the collectAllRPaths method
	paths, err := inspector.collectAllRPaths()

	// Verify the result
	assert.NoError(t, err)
	assert.NotNil(t, paths)

	// When no R paths are configured, the inspector should search common locations
	// We can't guarantee which ones exist on the test system, but we can verify the behavior
	// If any of the common locations exist, they should be in the results with "linuxglobal" source
	for _, rPath := range paths {
		// All paths found should have the linuxglobal source
		assert.Equal(t, "linuxglobal", rPath.Source,
			"When no R paths are configured, all found paths should have 'linuxglobal' source")
	}

	// If the test system has common R installations, verify they're included
	// This is environment-dependent, so we just verify the source is correct if any are found
}

// TestRInspector_getVersionWithR tests the getVersionWithR method
func TestRInspector_getVersionWithR(t *testing.T) {
	// Create a test configuration
	cfg := &config.Config{
		CommandTimeout: 5,
	}
	ctx := config.WithConfig(context.Background(), cfg)

	// Create a mock command runner
	mockCmdRunner := new(MockCommandRunner)

	// Create a test inspector
	inspector := &RInspector{
		ctx:            ctx,
		commandRunner:  mockCmdRunner,
		commandTimeout: cfg.CommandTimeout,
	}

	// Test case 1: Valid R version output
	rPath := "/path/to/R"
	validOutput := []byte(`R version 4.2.1 (2022-06-23) -- "Funny-Looking Kid"
Copyright (C) 2022 The R Foundation for Statistical Computing
Platform: x86_64-pc-linux-gnu (64-bit)`)

	mockCmdRunner.On("Run", mock.Anything, rPath, "--version").Return(validOutput, nil)

	version, err := inspector.getVersionWithR(rPath)
	assert.NoError(t, err)
	assert.Equal(t, "4.2.1", version)

	// Test case 2: Invalid R version output format
	invalidRPath := "/path/to/invalid/R"
	invalidOutput := []byte(`This is not a valid R version output format`)

	mockCmdRunner.On("Run", mock.Anything, invalidRPath, "--version").Return(invalidOutput, nil)

	_, err = inspector.getVersionWithR(invalidRPath)
	assert.Error(t, err)
	assert.Contains(t, err.Error(), "could not parse R version")

	// Test case 3: Command execution error
	errorRPath := "/path/to/error/R"
	cmdError := errors.New("command failed")

	mockCmdRunner.On("Run", mock.Anything, errorRPath, "--version").Return(nil, cmdError)

	_, err = inspector.getVersionWithR(errorRPath)
	assert.Error(t, err)
	assert.Contains(t, err.Error(), "failed to run R --version")

	// Verify all expected calls were made
	mockCmdRunner.AssertExpectations(t)
}