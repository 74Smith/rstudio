package config

import (
	"context"
	"testing"

	"github.com/stretchr/testify/assert"
)

func TestDefault(t *testing.T) {
	cfg := Default()

	assert.Equal(t, 0, cfg.Verbose)
	assert.Equal(t, []string{"python", "r"}, cfg.Languages)
	assert.Empty(t, cfg.PythonPaths)
	assert.Empty(t, cfg.RPaths)
	assert.Equal(t, "/usr/lib/rstudio-server/bin/positron-server/bundled/extensions/positron-python/python-env-tools/pet", cfg.PetExecutablePath)
	assert.Equal(t, 10, cfg.CommandTimeout)
}

func TestWithConfig(t *testing.T) {
	cfg := &Config{
		Verbose:           2,
		PythonPaths:       []string{"/path1", "/path2"},
		PetExecutablePath: "/custom/pet/path",
		CommandTimeout:    30,
	}

	ctx := context.Background()
	ctxWithConfig := WithConfig(ctx, cfg)

	assert.NotEqual(t, ctx, ctxWithConfig)

	retrievedCfg := FromContext(ctxWithConfig)
	assert.Equal(t, cfg, retrievedCfg)
	assert.Equal(t, 2, retrievedCfg.Verbose)
	assert.Equal(t, []string{"/path1", "/path2"}, retrievedCfg.PythonPaths)
	assert.Equal(t, "/custom/pet/path", retrievedCfg.PetExecutablePath)
	assert.Equal(t, 30, retrievedCfg.CommandTimeout)
}

func TestFromContext(t *testing.T) {
	cfg := &Config{
		Verbose:           1,
		PythonPaths:       []string{"/path/to/python"},
		PetExecutablePath: "/usr/local/bin/pet",
		CommandTimeout:    20,
	}

	ctx := WithConfig(context.Background(), cfg)

	retrievedCfg := FromContext(ctx)
	assert.Equal(t, cfg, retrievedCfg)
}

func TestFromContext_Panic(t *testing.T) {
	ctx := context.Background()

	assert.Panics(t, func() {
		_ = FromContext(ctx)
	})
}

func TestConfigModification(t *testing.T) {
	cfg := &Config{
		Verbose:           1,
		PythonPaths:       []string{"/path1"},
		PetExecutablePath: "/usr/local/bin/pet",
		CommandTimeout:    20,
	}

	ctx := WithConfig(context.Background(), cfg)

	cfg.Verbose = 2
	cfg.PythonPaths = append(cfg.PythonPaths, "/path2")
	cfg.CommandTimeout = 30
	cfg.PetExecutablePath = "/opt/bin/pet"

	retrievedCfg := FromContext(ctx)
	assert.Equal(t, 2, retrievedCfg.Verbose)
	assert.Equal(t, []string{"/path1", "/path2"}, retrievedCfg.PythonPaths)
	assert.Equal(t, "/opt/bin/pet", retrievedCfg.PetExecutablePath)
	assert.Equal(t, 30, retrievedCfg.CommandTimeout)
}

func TestShouldInspectLanguage(t *testing.T) {
	tests := []struct {
		name      string
		languages []string
		language  string
		expected  bool
	}{
		{
			name:      "empty languages list inspects all",
			languages: []string{},
			language:  "python",
			expected:  true,
		},
		{
			name:      "empty languages list inspects R",
			languages: []string{},
			language:  "r",
			expected:  true,
		},
		{
			name:      "only python enabled",
			languages: []string{"python"},
			language:  "python",
			expected:  true,
		},
		{
			name:      "only python enabled, R not enabled",
			languages: []string{"python"},
			language:  "r",
			expected:  false,
		},
		{
			name:      "only R enabled",
			languages: []string{"r"},
			language:  "r",
			expected:  true,
		},
		{
			name:      "only R enabled, python not enabled",
			languages: []string{"r"},
			language:  "python",
			expected:  false,
		},
		{
			name:      "both languages enabled",
			languages: []string{"python", "r"},
			language:  "python",
			expected:  true,
		},
		{
			name:      "both languages enabled, checking R",
			languages: []string{"python", "r"},
			language:  "r",
			expected:  true,
		},
		{
			name:      "unknown language not enabled",
			languages: []string{"python", "r"},
			language:  "ruby",
			expected:  false,
		},
	}

	for _, tt := range tests {
		t.Run(tt.name, func(t *testing.T) {
			cfg := &Config{
				Languages: tt.languages,
			}
			result := cfg.ShouldInspectLanguage(tt.language)
			assert.Equal(t, tt.expected, result)
		})
	}
}
