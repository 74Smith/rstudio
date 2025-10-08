// Package pet provides a client for interacting with Python Environment Tools.
package pet

import (
	"bufio"
	"bytes"
	"context"
	"fmt"
	"regexp"
	"strings"
	"time"

	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/config"
	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/models"
	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/utils"
)

// IPetClient is an interface for interacting with Python Environment Tools
type IPetClient interface {
	DiscoverEnvironments() ([]*models.PythonInterpreter, error)
	ResolveEnvironment(executable string) (*models.PythonInterpreter, error)
}

// Client is a client for interacting with Python Environment Tools.
type Client struct {
	workspacePaths    []string
	petExecutablePath string
	commandTimeout    int
	ctx               context.Context
	commandRunner     utils.CommandRunner
	symlinkResolver   utils.SymlinkResolverFunc
	maxSymlinkDepth   int
}

// Ensure Client implements IPetClient interface
var _ IPetClient = (*Client)(nil)

// NewClientWithContext creates a new PET client with values from context.
func NewClientWithContext(ctx context.Context) *Client {
	cfg := config.FromContext(ctx)
	return &Client{
		workspacePaths:    cfg.PythonPaths,
		petExecutablePath: cfg.PetExecutablePath,
		commandTimeout:    cfg.CommandTimeout,
		ctx:               ctx,
		commandRunner:     utils.NewExecCommandRunner(),
		symlinkResolver:   utils.ResolveSymlink,
		maxSymlinkDepth:   cfg.MaxSymlinkDepth,
	}
}

// DiscoverEnvironments discovers Python environments using the PET CLI tool.
func (c *Client) DiscoverEnvironments() ([]*models.PythonInterpreter, error) {
	execCtx, cancel := context.WithTimeout(c.ctx, time.Duration(c.commandTimeout)*time.Second)
	defer cancel()

	args := []string{"find", "--list"}
	args = append(args, c.workspacePaths...)

	output, err := c.commandRunner.Run(execCtx, c.petExecutablePath, args...)
	if err != nil {
		return nil, fmt.Errorf("failed to execute PET find command: %w", err)
	}

	environments, err := c.parseEnvironments(output)
	if err != nil {
		return nil, fmt.Errorf("failed to parse environments: %w", err)
	}

	return environments, nil
}

// parseEnvironments parses the output from PET CLI to extract Python environments.
func (c *Client) parseEnvironments(output []byte) ([]*models.PythonInterpreter, error) {
	var environments []*models.PythonInterpreter
	var currentEnv *models.PythonInterpreter
	inEnvironment := false

	scanner := bufio.NewScanner(bytes.NewReader(output))
	envHeaderRegex := regexp.MustCompile(`^Environment \((.*)\)$`)

	for scanner.Scan() {
		line := scanner.Text()
		trimmedLine := strings.TrimSpace(line)

		if matches := envHeaderRegex.FindStringSubmatch(trimmedLine); matches != nil {
			if currentEnv != nil {
				environments = append(environments, currentEnv)
			}

			source := strings.ToLower(matches[1])
			// If the environment is unknown but there's a provided python path, treat it as global
			if source == "unknown" {
				source = "global"
			}
			currentEnv = &models.PythonInterpreter{
				Source: source,
			}
			inEnvironment = true
			continue
		}

		if !inEnvironment || currentEnv == nil {
			continue
		}

		if trimmedLine == "" {
			inEnvironment = false
			continue
		}

		if strings.Contains(trimmedLine, ":") {
			parts := strings.SplitN(trimmedLine, ":", 2)
			if len(parts) == 2 {
				property := strings.TrimSpace(parts[0])
				value := strings.TrimSpace(parts[1])

				switch property {
				case "Executable":
					currentEnv.Executable = value
				case "Version":
					currentEnv.Version = value
				case "Name":
					currentEnv.Name = value
				}
			}
			continue
		}

	}

	if currentEnv != nil {
		environments = append(environments, currentEnv)
	}

	if err := scanner.Err(); err != nil {
		return nil, fmt.Errorf("error scanning output: %w", err)
	}

	return environments, nil
}

// ResolveEnvironment gets detailed information about a specific Python executable.
func (c *Client) ResolveEnvironment(executable string) (*models.PythonInterpreter, error) {
	execCtx, cancel := context.WithTimeout(c.ctx, time.Duration(c.commandTimeout)*time.Second)
	defer cancel()

	args := []string{"resolve", executable}

	output, err := c.commandRunner.Run(execCtx, c.petExecutablePath, args...)
	if err != nil {
		return nil, fmt.Errorf("failed to execute PET resolve command: %w", err)
	}
	environments, err := c.parseEnvironments(output)

	if err != nil {
		return nil, fmt.Errorf("failed to parse environment details: %w", err)
	}

	if len(environments) == 0 {
		return nil, fmt.Errorf("no environment information returned for %s", executable)
	}

	env := environments[0]

	// Use our symlink resolution functionality to find the root executable and chain
	rootExecutable, resolutionChain, err := c.symlinkResolver(env.Executable, c.maxSymlinkDepth)
	if err != nil {
		return nil, fmt.Errorf("failed to resolve symlinks for %s: %w", env.Executable, err)
	}

	env.RootExecutable = rootExecutable
	env.ResolutionChain = resolutionChain

	return env, nil
}
