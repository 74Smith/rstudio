package config

import (
	"context"
)

// Config stores the CLI configuration
type Config struct {
	// Verbose level for logging (0=warnings, 1=info, 2=debug, 3+=trace)
	Verbose int

	// PythonPaths are the paths to search for Python environments
	PythonPaths []string

	// RPaths are the paths to search for R environments
	RPaths []string

	// MaxSymlinkDepth is the maximum depth to follow symbolic links
	MaxSymlinkDepth int

	// PET parameters
	// PetExecutablePath is the path to the PET executable
	PetExecutablePath string
	// CommandTimeout is the timeout for PET commands in seconds
	CommandTimeout int
}

type configKey struct{}

// WithConfig adds the config to the provided context
func WithConfig(ctx context.Context, config *Config) context.Context {
	return context.WithValue(ctx, configKey{}, config)
}

// FromContext retrieves the config from the provided context
func FromContext(ctx context.Context) *Config {
	if config, ok := ctx.Value(configKey{}).(*Config); ok {
		return config
	}
	panic("context does not contain configuration")
}

// Default returns the default configuration
func Default() *Config {
	return &Config{
		Verbose:           0,
		PythonPaths:       []string{},
		RPaths:            []string{},
		MaxSymlinkDepth:   50,
		PetExecutablePath: "/usr/lib/rstudio-server/bin/positron-server/extensions/positron-python/python-env-tools/pet",
		CommandTimeout:    10,
	}
}
