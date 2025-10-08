package discovery

import (
	"context"

	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/config"
	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/models"
	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/pet"
)

// PythonInspector handles discovery and inspection of Python environments.
type PythonInspector struct {
	petClient pet.IPetClient
	paths     []string
	ctx       context.Context
}

// NewPythonInspector creates a new Python inspector.
func NewPythonInspector(ctx context.Context) *PythonInspector {
	cfg := config.FromContext(ctx)
	return &PythonInspector{
		petClient: pet.NewClientWithContext(ctx),
		paths:     cfg.PythonPaths,
		ctx:       ctx,
	}
}

// Inspect discovers and inspects Python environments.
func (pi *PythonInspector) Inspect() ([]*models.PythonInterpreter, error) {
	pythonEnvs, err := pi.petClient.DiscoverEnvironments()
	if err != nil {
		return nil, err
	}

	resolvedEnvs := make([]*models.PythonInterpreter, 0, len(pythonEnvs))

	for _, basicEnv := range pythonEnvs {
		detailedPythonEnv, err := pi.petClient.ResolveEnvironment(basicEnv.Executable)
		if err != nil {
			// TODO: log this error when we don't need stdout to be immutable
			continue
		}
		resolvedEnvs = append(resolvedEnvs, detailedPythonEnv)
	}

	return resolvedEnvs, nil
}
