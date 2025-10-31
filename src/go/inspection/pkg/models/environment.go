// Package models defines the data models for environments.
package models

import (
	"encoding/json"
)

// InterpreterType represents the type of interpreter (Python or R)
type InterpreterType string

const (
	// PythonType represents a Python interpreter
	PythonType InterpreterType = "python"
	// RType represents an R interpreter
	RType InterpreterType = "r"
)

// Interpreter represents a discovered language interpreter (Python or R).
type Interpreter struct {
	// Type of the interpreter (python or r)
	Type InterpreterType `json:"type"`

	// Full path to the executable (e.g., "/usr/bin/python3", "/usr/bin/R")
	Executable string `json:"executable"`

	// Full path to the actual binary executable, not a symlink
	RootExecutable string `json:"root_executable"`

	// Symlink resolution sequence from Executable to RootExecutable (primarily for Python)
	ResolutionChain []string `json:"resolution_chain,omitempty"`

	// Base installation path (primarily for R, e.g., "/usr")
	Path string `json:"path,omitempty"`

	// Version as a string (e.g., "3.9.7" for Python, "4.0.2" for R)
	Version string `json:"version"`

	// Source of the environment (e.g., "virtualenv", "conda", "system" for Python, or "system" for R)
	Source string `json:"source"`

	// Name of the environment if available (primarily for Python environments)
	Name string `json:"name,omitempty"`
}

// Environments is the top-level structure that contains all environment types
type Environments struct {
	// Flat list of all interpreters
	Interpreters []*Interpreter `json:"interpreters"`
}

// ToJSON converts the environments to a JSON string.
func (env *Environments) ToJSON() (string, error) {
	bytes, err := json.MarshalIndent(env, "", "  ")
	if err != nil {
		return "", err
	}
	return string(bytes), nil
}

// NewEnvironments creates a new Environments struct with the given interpreters
func NewEnvironments(interpreters []*Interpreter) *Environments {
	return &Environments{
		Interpreters: interpreters,
	}
}

// GetPythonInterpreters returns all Python interpreters from the environment
func (env *Environments) GetPythonInterpreters() []*Interpreter {
	var pythonInterpreters []*Interpreter
	for _, interpreter := range env.Interpreters {
		if interpreter.Type == PythonType {
			pythonInterpreters = append(pythonInterpreters, interpreter)
		}
	}
	return pythonInterpreters
}

// GetRInterpreters returns all R interpreters from the environment
func (env *Environments) GetRInterpreters() []*Interpreter {
	var rInterpreters []*Interpreter
	for _, interpreter := range env.Interpreters {
		if interpreter.Type == RType {
			rInterpreters = append(rInterpreters, interpreter)
		}
	}
	return rInterpreters
}
