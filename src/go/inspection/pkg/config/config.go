package config

import (
	"context"
)

// Config stores the CLI configuration
type Config struct {
	// Verbose level for logging (0=warnings, 1=info, 2=debug, 3+=trace)
	Verbose int

	// Languages to inspect (e.g., "python", "r"). Empty means all languages.
	Languages []string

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

// ShouldInspectLanguage returns true if the given language should be inspected
func (c *Config) ShouldInspectLanguage(language string) bool {
	// If no languages specified, inspect all
	if len(c.Languages) == 0 {
		return true
	}

	// Check if the language is in the list
	for _, lang := range c.Languages {
		if lang == language {
			return true
		}
	}
	return false
}

// Default returns the default configuration
func Default() *Config {
	return &Config{
		Verbose:         0,
		Languages:       []string{"python", "r"}, // Default to all languages
		PythonPaths:     []string{},
		RPaths:          []string{},
		MaxSymlinkDepth: 5,
		// Note: This is hardcoded to the bundled Positron PET path, which may not be the same as the active Positron installation if the environment has an upgraded Positron.
		PetExecutablePath: "/usr/lib/rstudio-server/bin/positron-server/bundled/extensions/positron-python/python-env-tools/pet",
		CommandTimeout:    10,
	}
}
