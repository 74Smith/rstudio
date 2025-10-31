package discovery

import (
	"context"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"regexp"
	"strings"

	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/config"
	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/models"
	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/utils"
)

// RInspector handles discovery and inspection of R environments.
type RInspector struct {
	paths          []string
	ctx            context.Context
	commandRunner  utils.CommandRunner
	commandTimeout int
}

type RPath struct {
	Path   string
	Source string
}

// NewRInspector creates a new R inspector.
func NewRInspector(ctx context.Context) *RInspector {
	cfg := config.FromContext(ctx)
	return &RInspector{
		paths:          cfg.RPaths,
		ctx:            ctx,
		commandRunner:  utils.NewExecCommandRunner(),
		commandTimeout: cfg.CommandTimeout,
	}
}

// Inspect discovers and inspects R environments
func (ri *RInspector) Inspect() ([]*models.Interpreter, error) {
	paths, err := ri.collectAllRPaths()
	if err != nil {
		return nil, err
	}

	interpreters, err := ri.inspectRPaths(paths)
	if err != nil {
		return nil, err
	}

	return interpreters, nil
}

// collectAllRPaths collects all potential R executable paths
func (ri *RInspector) collectAllRPaths() ([]RPath, error) {
	pathSet := make(map[string]RPath)

	for _, path := range ri.paths {
		paths, err := ri.findRPathsInDirectory(path)
		if err != nil {
			continue
		}
		for _, p := range paths {
			pathSet[p] = RPath{Path: p, Source: "global"}
		}
	}

	commonPaths, err := ri.findRPathsInCommonLocations()
	if err == nil {
		for _, p := range commonPaths {
			pathSet[p] = RPath{Path: p, Source: "linuxglobal"}
		}
	}

	result := make([]RPath, 0, len(pathSet))
	for path := range pathSet {
		result = append(result, RPath{Path: path, Source: pathSet[path].Source})
	}

	return result, nil
}

// inspectRPaths inspects each R executable path and returns detailed information
func (ri *RInspector) inspectRPaths(rExecutables []RPath) ([]*models.Interpreter, error) {
	interpreters := make([]*models.Interpreter, 0, len(rExecutables))

	for _, rExecutable := range rExecutables {
		version, err := ri.getVersionWithR(rExecutable.Path)
		if err != nil {
			return nil, fmt.Errorf("failed to get R version for %s: %w", rExecutable, err)
		}

		executableDir := filepath.Dir(rExecutable.Path)
		// If the path ends with "/bin", use its parent directory instead
		rPath := executableDir
		if filepath.Base(executableDir) == "bin" {
			rPath = filepath.Dir(executableDir)
		}

		cfg := config.FromContext(ri.ctx)
		resolvedPath, resolutionChain, err := utils.ResolveSymlink(rExecutable.Path, cfg.MaxSymlinkDepth)
		if err != nil {
			resolvedPath = rExecutable.Path
		}

		interpreter := &models.Interpreter{
			Type:            models.RType,
			Executable:      rExecutable.Path,
			RootExecutable:  resolvedPath,
			ResolutionChain: resolutionChain,
			Path:            rPath,
			Version:         version,
			Source:          rExecutable.Source,
		}

		interpreters = append(interpreters, interpreter)
	}

	return interpreters, nil
}

// findRPathsInDirectory looks for R executable paths in the specified directory and its subdirectories
func (ri *RInspector) findRPathsInDirectory(path string) ([]string, error) {
	paths := make([]string, 0)

	// Check if the path itself is an R executable
	if ri.isRExecutable(path) {
		paths = append(paths, path)
		return paths, nil
	}

	info, err := os.Stat(path)
	if err != nil || !info.IsDir() {
		return nil, nil
	}

	// Look for R executables in the directory and its bin subdirectory
	candidates := []string{
		filepath.Join(path, "R"),
		filepath.Join(path, "bin", "R"),
	}

	for _, candidate := range candidates {
		if ri.isRExecutable(candidate) {
			paths = append(paths, candidate)
		}
	}

	// Always check first-level subdirectories (for cases like /opt/R/4.x.x/bin/R)
	// even if we found R in the current directory
	entries, err := os.ReadDir(path)
	if err != nil {
		return paths, nil // Return what we have so far
	}

	for _, entry := range entries {
		subPath := filepath.Join(path, entry.Name())

		// Check for R in the subdirectory or its bin directory
		subPathR := filepath.Join(subPath, "R")
		subPathBinR := filepath.Join(subPath, "bin", "R")

		if ri.isRExecutable(subPathR) {
			paths = append(paths, subPathR)
		}

		if ri.isRExecutable(subPathBinR) {
			paths = append(paths, subPathBinR)
		}
	}

	return paths, nil
}

// findRPathsInCommonLocations searches for R executable paths in standard installation locations
func (ri *RInspector) findRPathsInCommonLocations() ([]string, error) {
	paths := make([]string, 0)

	// Define common locations for Linux only
	commonLocations := []string{
		"/usr/bin/R",
		"/usr/local/bin/R",
	}

	if rFromPath, err := exec.LookPath("R"); err == nil && rFromPath != "" {
		paths = append(paths, rFromPath)
	}

	// Check common locations
	for _, location := range commonLocations {
		if ri.isRExecutable(location) {
			paths = append(paths, location)
		}
	}

	return paths, nil
}

// isRExecutable checks if the given path is an R executable
func (ri *RInspector) isRExecutable(path string) bool {
	if filepath.Base(path) != "R" {
		return false
	}

	info, err := os.Lstat(path)
	if err != nil {
		return false
	}

	if info.Mode()&os.ModeSymlink != 0 {
		info, err = os.Stat(path)
		if err != nil {
			return false
		}
	}

	if !info.Mode().IsRegular() {
		return false
	}

	if info.Mode().Perm()&0o111 == 0 {
		return false
	}

	return true
}

// getVersionWithR attempts to get the R version using the R executable directly
func (ri *RInspector) getVersionWithR(rPath string) (string, error) {
	output, err := ri.commandRunner.Run(ri.ctx, rPath, "--version")
	if err != nil {
		return "", fmt.Errorf("failed to run R --version: %w", err)
	}

	outputStr := strings.TrimSpace(string(output))
	versionPattern := regexp.MustCompile(`R version (\d+\.\d+\.\d+)`)
	matches := versionPattern.FindStringSubmatch(outputStr)
	if len(matches) < 2 {
		return "", fmt.Errorf("could not parse R version from output: %s", outputStr)
	}

	return matches[1], nil
}
