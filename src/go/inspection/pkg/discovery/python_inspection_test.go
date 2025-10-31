package discovery

import (
	"context"
	"testing"

	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/config"
	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/models"
	"github.com/stretchr/testify/assert"
	"github.com/stretchr/testify/mock"
)

type MockPetClient struct {
	mock.Mock
}

func (m *MockPetClient) DiscoverEnvironments() ([]*models.Interpreter, error) {
	args := m.Called()
	if args.Get(0) == nil {
		return nil, args.Error(1)
	}
	return args.Get(0).([]*models.Interpreter), args.Error(1)
}

func (m *MockPetClient) ResolveEnvironment(executable string) (*models.Interpreter, error) {
	args := m.Called(executable)
	if args.Get(0) == nil {
		return nil, args.Error(1)
	}
	return args.Get(0).(*models.Interpreter), args.Error(1)
}

func TestNewPythonInspector(t *testing.T) {
	cfg := &config.Config{
		PythonPaths: []string{"/path/to/python", "/another/path"},
	}
	ctx := config.WithConfig(context.Background(), cfg)

	inspector := NewPythonInspector(ctx)

	assert.NotNil(t, inspector)
	assert.Equal(t, cfg.PythonPaths, inspector.paths)
	assert.Equal(t, ctx, inspector.ctx)
	assert.NotNil(t, inspector.petClient)
}

func TestInspect(t *testing.T) {
	cfg := &config.Config{
		PythonPaths: []string{"/path/to/python"},
	}
	ctx := config.WithConfig(context.Background(), cfg)

	mockPetClient := new(MockPetClient)
	inspector := &PythonInspector{
		petClient: mockPetClient,
		paths:     cfg.PythonPaths,
		ctx:       ctx,
	}


	discoveredEnvs := []*models.Interpreter{
		{
			Type:       models.PythonType,
			Executable: "/path/to/python/bin/python3",
			Version:    "3.9.0",
			Source:     "virtualenv",
			Name:       "env1",
		},
		{
			Type:       models.PythonType,
			Executable: "/another/path/python",
			Version:    "3.10.0",
			Source:     "global",
			Name:       "global",
		},
	}
	mockPetClient.On("DiscoverEnvironments").Return(discoveredEnvs, nil)

	resolvedEnv1 := &models.Interpreter{
		Type:           models.PythonType,
		Executable:     "/path/to/python/bin/python3",
		Version:        "3.9.0",
		Source:         "virtualenv",
		Name:           "env1",
		RootExecutable: "/usr/bin/python3.9",
		ResolutionChain: []string{"/path/to/python/bin/python3", "/usr/bin/python3.9", "/usr/local/bin/python3"},
	}
	mockPetClient.On("ResolveEnvironment", discoveredEnvs[0].Executable).Return(resolvedEnv1, nil)

	resolvedEnv2 := &models.Interpreter{
		Type:           models.PythonType,
		Executable:     "/another/path/python",
		Version:        "3.10.0",
		Source:         "global",
		Name:           "global",
		RootExecutable: "/usr/bin/python3.10",
		ResolutionChain: []string{"/another/path/python", "/usr/bin/python3.10"},
	}
	mockPetClient.On("ResolveEnvironment", discoveredEnvs[1].Executable).Return(resolvedEnv2, nil)

	result, err := inspector.Inspect()

	assert.NoError(t, err)
	assert.NotNil(t, result)
	assert.Len(t, result, 2)
	assert.Equal(t, resolvedEnv1, result[0])
	assert.Equal(t, resolvedEnv2, result[1])

	mockPetClient.AssertExpectations(t)
}

func TestInspect_DiscoveryError(t *testing.T) {
	cfg := &config.Config{
		PythonPaths: []string{"/path/to/python"},
	}
	ctx := config.WithConfig(context.Background(), cfg)

	mockPetClient := new(MockPetClient)
	inspector := &PythonInspector{
		petClient: mockPetClient,
		paths:     cfg.PythonPaths,
		ctx:       ctx,
	}

	mockPetClient.On("DiscoverEnvironments").Return(nil, assert.AnError)

	result, err := inspector.Inspect()

	assert.Error(t, err)
	assert.Nil(t, result)
	assert.Equal(t, assert.AnError, err)

	mockPetClient.AssertExpectations(t)
}

func TestInspect_ResolutionError(t *testing.T) {
	cfg := &config.Config{
		PythonPaths: []string{"/path/to/python"},
	}
	ctx := config.WithConfig(context.Background(), cfg)

	mockPetClient := new(MockPetClient)
	inspector := &PythonInspector{
		petClient: mockPetClient,
		paths:     cfg.PythonPaths,
		ctx:       ctx,
	}


	discoveredEnvs := []*models.Interpreter{
		{
			Type:       models.PythonType,
			Executable: "/path/to/python/bin/python3",
			Version:    "3.9.0",
			Source:     "virtualenv",
			Name:       "env1",
		},
		{
			Type:       models.PythonType,
			Executable: "/bad/path/python",
			Version:    "unknown",
			Source:     "global",
			Name:       "bad",
		},
	}
	mockPetClient.On("DiscoverEnvironments").Return(discoveredEnvs, nil)

	resolvedEnv1 := &models.Interpreter{
		Type:           models.PythonType,
		Executable:     "/path/to/python/bin/python3",
		Version:        "3.9.0",
		Source:         "virtualenv",
		Name:           "env1",
		RootExecutable: "/usr/bin/python3.9",
		ResolutionChain: []string{"/usr/bin/python3.9"},
	}
	mockPetClient.On("ResolveEnvironment", discoveredEnvs[0].Executable).Return(resolvedEnv1, nil)
	mockPetClient.On("ResolveEnvironment", discoveredEnvs[1].Executable).Return(nil, assert.AnError)

	result, err := inspector.Inspect()

	assert.NoError(t, err)
	assert.NotNil(t, result)
	assert.Len(t, result, 1)
	assert.Equal(t, resolvedEnv1, result[0])

	mockPetClient.AssertExpectations(t)
}
