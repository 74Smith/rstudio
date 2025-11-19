package discovery

import (
	"context"

	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/config"
	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/models"
)

func DiscoverEnvironment(ctx context.Context) (*models.Environments, error) {
	var allInterpreters []*models.Interpreter
	cfg := config.FromContext(ctx)

	// Inspect Python environments if enabled
	if cfg.ShouldInspectLanguage("python") {
		pythonInspector := NewPythonInspector(ctx)
		pythonInterpreters, err := pythonInspector.Inspect()
		if err != nil {
			return nil, err
		}
		allInterpreters = append(allInterpreters, pythonInterpreters...)
	}

	// Inspect R environments if enabled
	if cfg.ShouldInspectLanguage("r") {
		rInspector := NewRInspector(ctx)
		rInterpreters, err := rInspector.Inspect()
		if err != nil {
			return nil, err
		}
		allInterpreters = append(allInterpreters, rInterpreters...)
	}

	return models.NewEnvironments(allInterpreters), nil
}
