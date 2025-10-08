// Package models defines the data models for environments.
package models

import (
	"encoding/json"
)

// PythonInterpreter represents a discovered Python interpreter.
type PythonInterpreter struct {
	// Full path to the Python executable (e.g., "/usr/bin/python3")
	Executable string `json:"executable"`

	// Full path to the actual binary Python executable, not a symlink
	RootExecutable string `json:"root_executable"`

	// Symlink resolution sequence from Executable to RootExecutable
	ResolutionChain []string `json:"resolution_chain,omitempty"`

	// Python version as a string (e.g., "3.9.7").
	Version string `json:"version"`

	// Source of the Python environment (e.g., "virtualenv", "conda", "system").
	Source string `json:"source"`

	// Name of the environment if available.
	Name string `json:"name,omitempty"`
}

type RInterpreter struct {
	// Full path to the R executable (e.g., "/usr/bin/R")
	Executable string `json:"executable"`

	// RScript path (e.g., "/usr/bin/Rscript")
	Path string `json:"path"`

	// R version as a string (e.g., "4.0.2").
	Version string `json:"version"`
}

// PythonEnvironment holds a collection of Python interpreters
type PythonEnvironment struct {
	Interpreters []*PythonInterpreter `json:"interpreters"`
}

type REnvironment struct {
	Interpreters []*RInterpreter `json:"interpreters"`
}

// Environments is the top-level structure that contains all environment types
type Environments struct {
	Python PythonEnvironment `json:"python"`
	R      REnvironment      `json:"r"`
}

// ToJSON converts the environments to a JSON string.
func (env *Environments) ToJSON() (string, error) {
	bytes, err := json.MarshalIndent(env, "", "  ")
	if err != nil {
		return "", err
	}
	return string(bytes), nil
}

// NewEnvironments creates a new Environments struct from a slice of PythonInterpreters
func NewEnvironments(pythonInterpreters []*PythonInterpreter, rInterpreters []*RInterpreter) *Environments {
	return &Environments{
		Python: PythonEnvironment{
			Interpreters: pythonInterpreters,
		},
		R: REnvironment{
			Interpreters: rInterpreters,
		},
	}
}
