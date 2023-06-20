// Copyright 2022 RStudio, PBC

package store

import (
	"embed"
	"encoding/json"
	"fmt"
	"io/fs"
	"strings"

	"github.com/imulab/go-scim/pkg/v2/crud"
	"github.com/imulab/go-scim/pkg/v2/spec"
)

var (
	//go:embed schemas/*
	schemas embed.FS
	//go:embed user_resource_type.json
	userResourceTypeBytes []byte
	userResourceType      = &spec.ResourceType{}
)

func UserResourceType() *spec.ResourceType {
	return userResourceType
}

func init() {
	// Register all the embedded schemas. This will panic instead of
	// erroring (since all errors would be programmer errors in this case)
	// so we ignore the return value.
	_ = fs.WalkDir(schemas, ".", func(path string, d fs.DirEntry, err error) error {
		mustRegisterSchemaAtPath(schemas, path)
		return nil
	})

	// Read in resource types.
	err := userResourceType.UnmarshalJSON(userResourceTypeBytes)
	if err != nil {
		panic(fmt.Sprintf("decoding user_resource_type.json: %v", err))
	}
	crud.Register(userResourceType)
}

// mustRegisterSchemaAtPath reads the JSON-encoded schema file at path and
// registers it in the global registry. I/O or JSON-related errors will cause a
// panic.
func mustRegisterSchemaAtPath(fsys fs.FS, path string) {
	// Ignore non-json files that may have ended up in the directory by
	// accident.
	if !strings.HasSuffix(path, "json") {
		return
	}
	f, err := fsys.Open(path)
	if err != nil {
		panic(fmt.Sprintf("failed to open schema file: %v", err))
	}
	schema := spec.Schema{}
	err = json.NewDecoder(f).Decode(&schema)
	if err != nil {
		panic(fmt.Sprintf("failed to decode schema file: %v", err))
	}
	spec.Schemas().Register(&schema)
}
