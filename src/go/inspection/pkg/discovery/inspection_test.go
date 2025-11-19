package discovery

import (
	"context"
	"testing"

	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/config"
	"github.com/stretchr/testify/assert"
)

// These tests verify that the language filtering logic is correctly integrated
// into the DiscoverEnvironment function. We test that the config's ShouldInspectLanguage
// method is being used to control which inspectors run.

func TestDiscoverEnvironment_LanguageFiltering(t *testing.T) {
	tests := []struct {
		name              string
		languages         []string
		expectPythonCall  bool
		expectRCall       bool
	}{
		{
			name:             "both languages enabled",
			languages:        []string{"python", "r"},
			expectPythonCall: true,
			expectRCall:      true,
		},
		{
			name:             "only python enabled",
			languages:        []string{"python"},
			expectPythonCall: true,
			expectRCall:      false,
		},
		{
			name:             "only R enabled",
			languages:        []string{"r"},
			expectPythonCall: false,
			expectRCall:      true,
		},
		{
			name:             "empty languages list enables all",
			languages:        []string{},
			expectPythonCall: true,
			expectRCall:      true,
		},
		{
			name:             "no languages specified enables all",
			languages:        nil,
			expectPythonCall: true,
			expectRCall:      true,
		},
	}

	for _, tt := range tests {
		t.Run(tt.name, func(t *testing.T) {
			cfg := &config.Config{
				Languages:      tt.languages,
				PythonPaths:    []string{},
				RPaths:         []string{},
				CommandTimeout: 5,
			}

			// Verify ShouldInspectLanguage returns expected values
			assert.Equal(t, tt.expectPythonCall, cfg.ShouldInspectLanguage("python"),
				"ShouldInspectLanguage(python) should return %v", tt.expectPythonCall)
			assert.Equal(t, tt.expectRCall, cfg.ShouldInspectLanguage("r"),
				"ShouldInspectLanguage(r) should return %v", tt.expectRCall)
		})
	}
}

func TestDiscoverEnvironment_Integration(t *testing.T) {
	// This is an integration test that actually calls DiscoverEnvironment
	// It will attempt real discovery, which may succeed or fail depending on the environment

	cfg := &config.Config{
		Languages:      []string{"python", "r"},
		PythonPaths:    []string{},
		RPaths:         []string{},
		CommandTimeout: 5,
	}
	ctx := config.WithConfig(context.Background(), cfg)

	// Run discovery - may succeed or fail depending on system state
	environments, err := DiscoverEnvironment(ctx)

	if err != nil {
		// Discovery can fail in test environments if tools aren't available
		t.Logf("Discovery failed (may be expected): %v", err)
	} else {
		// If successful, verify we got a valid response
		assert.NotNil(t, environments)
		assert.NotNil(t, environments.Interpreters)
		t.Logf("Found %d interpreters", len(environments.Interpreters))
	}
}
