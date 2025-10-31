package pet

import (
	"context"
	"errors"
	"os"
	"testing"

	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/config"
	"github.com/rstudio/rstudio-pro/src/go/inspector/pkg/utils"
	"github.com/stretchr/testify/assert"
	"github.com/stretchr/testify/mock"
	"github.com/stretchr/testify/require"
)

// MockCommandRunner implements the utils.CommandRunner interface for testing
type MockCommandRunner struct {
	mock.Mock
}

// Make sure MockCommandRunner implements utils.CommandRunner
var _ utils.CommandRunner = (*MockCommandRunner)(nil)

func (m *MockCommandRunner) Run(ctx context.Context, name string, args ...string) ([]byte, error) {
	mockArgs := mock.Arguments{ctx, name}
	for _, arg := range args {
		mockArgs = append(mockArgs, arg)
	}
	returnValues := m.Called(mockArgs...)
	return returnValues.Get(0).([]byte), returnValues.Error(1)
}

func TestNewClientWithContext(t *testing.T) {
	cfg := &config.Config{
		Verbose:           2,
		PythonPaths:       []string{"/path1", "/path2"},
		PetExecutablePath: "/custom/pet/path",
		CommandTimeout:    30,
	}
	ctx := config.WithConfig(context.Background(), cfg)

	client := NewClientWithContext(ctx)
	assert.NotNil(t, client)
	assert.Equal(t, []string{"/path1", "/path2"}, client.workspacePaths)
	assert.Equal(t, "/custom/pet/path", client.petExecutablePath)
	assert.Equal(t, 30, client.commandTimeout)
	assert.Equal(t, ctx, client.ctx)
	assert.NotNil(t, client.commandRunner)
}

func TestDiscoverEnvironments(t *testing.T) {
	mockRunner := new(MockCommandRunner)
	client := &Client{
		workspacePaths:    []string{"/path1", "/path2"},
		petExecutablePath: "/opt/pet",
		commandTimeout:    10,
		ctx:               context.Background(),
		commandRunner:     mockRunner,
	}

	mockOutput := []byte(`Environment (VirtualEnv)
Executable  : /path/to/venv/bin/python
Version     : 3.9.7
Name        : venv
Prefix      : /path/to/venv
Architecture: 64bit
Symlinks    : "/usr/local/bin/python3", "/usr/bin/python3.9"

Environment (Global)
Executable  : /usr/bin/python
Version     : 3.8.10
Name        : system
Prefix      : /usr
Architecture: 64bit

`)

	mockRunner.On("Run", mock.Anything, "/opt/pet", "find", "--list", "/path1", "/path2").Return(mockOutput, nil)

	envs, err := client.DiscoverEnvironments()
	require.NoError(t, err)
	assert.Len(t, envs, 2)

	assert.Equal(t, "/path/to/venv/bin/python", envs[0].Executable)
	assert.Equal(t, "3.9.7", envs[0].Version)
	assert.Equal(t, "virtualenv", envs[0].Source)
	assert.Equal(t, "venv", envs[0].Name)

	assert.Equal(t, "/usr/bin/python", envs[1].Executable)
	assert.Equal(t, "3.8.10", envs[1].Version)
	assert.Equal(t, "global", envs[1].Source)
	assert.Equal(t, "system", envs[1].Name)

	mockRunner.AssertExpectations(t)
}

func TestDiscoverEnvironments_UnknownToGlobal(t *testing.T) {
	mockRunner := new(MockCommandRunner)
	client := &Client{
		workspacePaths:    []string{"/path1", "/path2"},
		petExecutablePath: "/opt/pet",
		commandTimeout:    10,
		ctx:               context.Background(),
		commandRunner:     mockRunner,
	}

	mockOutput := []byte(`Environment (Unknown)
Executable  : /opt/python/bin/python3
Version     : 3.11.2
Name        : unknown
Prefix      : /opt/python
Architecture: 64bit

`)

	mockRunner.On("Run", mock.Anything, "/opt/pet", "find", "--list", "/path1", "/path2").Return(mockOutput, nil)

	envs, err := client.DiscoverEnvironments()
	require.NoError(t, err)
	assert.Len(t, envs, 1)

	// Verify that the Unknown environment has been converted to Global
	assert.Equal(t, "/opt/python/bin/python3", envs[0].Executable)
	assert.Equal(t, "3.11.2", envs[0].Version)
	assert.Equal(t, "global", envs[0].Source) // This should be "global" not "unknown"
	assert.Equal(t, "unknown", envs[0].Name)

	mockRunner.AssertExpectations(t)
}

func TestDiscoverEnvironments_Error(t *testing.T) {
	mockRunner := new(MockCommandRunner)
	client := &Client{
		workspacePaths:    []string{"/path1", "/path2"},
		petExecutablePath: "/opt/pet",
		commandTimeout:    10,
		ctx:               context.Background(),
		commandRunner:     mockRunner,
	}

	mockErr := errors.New("command failed")
	mockRunner.On("Run", mock.Anything, "/opt/pet", "find", "--list", "/path1", "/path2").Return([]byte{}, mockErr)

	envs, err := client.DiscoverEnvironments()
	require.Error(t, err)
	assert.Nil(t, envs)
	assert.Contains(t, err.Error(), "failed to execute PET find command")

	mockRunner.AssertExpectations(t)
}

// mockSymlinkResolver is a mock implementation of utils.SymlinkResolverFunc
func mockSymlinkResolver(path string, maxSymlinkDepth int) (string, []string, error) {
	switch path {
	case "/path/to/venv/bin/python":
		return "/path/to/venv/bin/python3.9",
			[]string{"/path/to/venv/bin/python", "/path/to/venv/bin/python3", "/path/to/venv/bin/python3.9"},
			nil
	case "/non/existent/python":
		return "", []string{}, os.ErrNotExist
	default:
		return "", nil, os.ErrNotExist
	}
}

func TestResolveEnvironment(t *testing.T) {
	mockRunner := new(MockCommandRunner)

	client := &Client{
		workspacePaths:    []string{},
		petExecutablePath: "/opt/pet",
		commandTimeout:    10,
		ctx:               context.Background(),
		commandRunner:     mockRunner,
		symlinkResolver:   mockSymlinkResolver,
	}

	mockOutput := []byte(`Environment (VirtualEnv)
Executable  : /path/to/venv/bin/python
Version     : 3.9.7
Name        : venv
Prefix      : /path/to/venv
Architecture: 64bit
`)

	mockRunner.On("Run", mock.Anything, "/opt/pet", "resolve", "/path/to/venv/bin/python").Return(mockOutput, nil)

	env, err := client.ResolveEnvironment("/path/to/venv/bin/python")
	require.NoError(t, err)
	assert.NotNil(t, env)

	assert.Equal(t, "/path/to/venv/bin/python", env.Executable)
	assert.Equal(t, "/path/to/venv/bin/python3.9", env.RootExecutable)
	assert.Equal(t, []string{"/path/to/venv/bin/python", "/path/to/venv/bin/python3", "/path/to/venv/bin/python3.9"}, env.ResolutionChain)
	assert.Equal(t, "3.9.7", env.Version)
	assert.Equal(t, "virtualenv", env.Source)
	assert.Equal(t, "venv", env.Name)

	mockRunner.AssertExpectations(t)
}

func TestResolveEnvironment_UnknownToGlobal(t *testing.T) {
	mockRunner := new(MockCommandRunner)

	client := &Client{
		workspacePaths:    []string{},
		petExecutablePath: "/opt/pet",
		commandTimeout:    10,
		ctx:               context.Background(),
		commandRunner:     mockRunner,
		symlinkResolver:   mockSymlinkResolver,
	}

	mockOutput := []byte(`Environment (Unknown)
Executable  : /path/to/venv/bin/python
Version     : 3.9.7
Name        : venv
Prefix      : /path/to/venv
Architecture: 64bit
`)

	mockRunner.On("Run", mock.Anything, "/opt/pet", "resolve", "/path/to/venv/bin/python").Return(mockOutput, nil)

	env, err := client.ResolveEnvironment("/path/to/venv/bin/python")
	require.NoError(t, err)
	assert.NotNil(t, env)

	assert.Equal(t, "/path/to/venv/bin/python", env.Executable)
	assert.Equal(t, "/path/to/venv/bin/python3.9", env.RootExecutable)
	assert.Equal(t, []string{"/path/to/venv/bin/python", "/path/to/venv/bin/python3", "/path/to/venv/bin/python3.9"}, env.ResolutionChain)
	assert.Equal(t, "3.9.7", env.Version)
	assert.Equal(t, "global", env.Source) // This should be "global" not "unknown"
	assert.Equal(t, "venv", env.Name)

	mockRunner.AssertExpectations(t)
}

func TestResolveEnvironment_Error(t *testing.T) {
	mockRunner := new(MockCommandRunner)

	client := &Client{
		workspacePaths:    []string{},
		petExecutablePath: "/opt/pet",
		commandTimeout:    10,
		ctx:               context.Background(),
		commandRunner:     mockRunner,
		symlinkResolver:   mockSymlinkResolver,
	}

	mockErr := errors.New("command failed")
	mockRunner.On("Run", mock.Anything, "/opt/pet", "resolve", "/bad/path/python").Return([]byte{}, mockErr)

	env, err := client.ResolveEnvironment("/bad/path/python")
	assert.Error(t, err)
	assert.Nil(t, env)
	assert.Contains(t, err.Error(), "failed to execute PET resolve command")

	mockRunner.AssertExpectations(t)
}

func TestResolveEnvironment_SymlinkError(t *testing.T) {
	mockRunner := new(MockCommandRunner)

	client := &Client{
		workspacePaths:    []string{},
		petExecutablePath: "/opt/pet",
		commandTimeout:    10,
		ctx:               context.Background(),
		commandRunner:     mockRunner,
		symlinkResolver:   mockSymlinkResolver,
	}

	mockOutput := []byte(`Environment (VirtualEnv)
Executable  : /non/existent/python
Version     : 3.9.7
Name        : venv
Prefix      : /non/existent
Architecture: 64bit
`)

	mockRunner.On("Run", mock.Anything, "/opt/pet", "resolve", "/non/existent/python").Return(mockOutput, nil)

	env, err := client.ResolveEnvironment("/non/existent/python")
	assert.Error(t, err)
	assert.Nil(t, env)
	assert.Contains(t, err.Error(), "failed to resolve symlinks")

	mockRunner.AssertExpectations(t)
}
