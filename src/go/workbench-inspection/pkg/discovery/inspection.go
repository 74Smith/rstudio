package discovery

import (
	"context"

	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/models"
)

func DiscoverEnvironment(ctx context.Context) (*models.Environments, error) {
	// Inspect Python environments
	pythonInspector := NewPythonInspector(ctx)
	pythonInterpreters, err := pythonInspector.Inspect()
	if err != nil {
		return nil, err
	}

	// Inspect R environments
	rInspector := NewRInspector(ctx)
	rInterpreters, err := rInspector.Inspect()
	if err != nil {
		return nil, err
	}

	return models.NewEnvironments(pythonInterpreters, rInterpreters), nil
}
