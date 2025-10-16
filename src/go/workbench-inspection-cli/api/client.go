/*
 * client.go
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

package api

import (
	"log/slog"
	"os"

	"github.com/rstudio/rstudio-pro/src/go/runtime-cli/rpcsend"
)

// RuntimeClient is a client for interacting with the RStudio Server runtime API
type RuntimeClient struct {
	Logger    *slog.Logger
	Verbosity int
}

func NewRuntimeClient(verboseLevel int) *RuntimeClient {
	// Map verbosity levels to slog levels (0-2)
	var level slog.Level
	switch verboseLevel {
	case 0:
		level = slog.LevelError
	case 1:
		level = slog.LevelInfo
	case 2:
		level = slog.LevelDebug
	default:
		if verboseLevel < 0 {
			level = slog.LevelError
		} else {
			level = slog.LevelDebug // For values > 2
		}
	}

	// Create a logger with the appropriate level
	handler := slog.NewTextHandler(os.Stderr, &slog.HandlerOptions{
		Level: level,
	})
	logger := slog.New(handler)

	return &RuntimeClient{
		Logger:    logger,
		Verbosity: verboseLevel,
	}
}

// AddRuntimes adds one or more runtimes to the server
func (c *RuntimeClient) AddRuntimes(runtimesJSON string) (string, error) {
	c.Logger.Debug("Adding runtime with JSON", "json", runtimesJSON)

	params := []any{runtimesJSON}
	result, err := rpcsend.Call("/runtime_rpc/add_runtimes", params, c.Logger, c.Verbosity)
	if err != nil {
		return "", err
	}

	return result, nil
}

// ListRuntimes lists runtimes from the server
func (c *RuntimeClient) ListRuntimes(clusterName, resourceId string) (string, error) {
	c.Logger.Debug("Listing runtimes with filters", "cluster_name", clusterName, "resource_id", resourceId)

	params := []any{}
	if clusterName != "" || resourceId != "" {
		paramsObj := map[string]any{}
		if clusterName != "" {
			paramsObj["cluster_name"] = clusterName
		}
		if resourceId != "" {
			paramsObj["resource_id"] = resourceId
		}
		params = []any{paramsObj}
	}

	result, err := rpcsend.Call("/runtime_rpc/list_runtimes", params, c.Logger, c.Verbosity)
	if err != nil {
		return "", err
	}

	c.Logger.Debug("Got result", "result", result)

	return result, nil
}

// DeleteRuntimeByID deletes a runtime by ID
func (c *RuntimeClient) DeleteRuntimeByID(runtimeID string) (string, error) {
	c.Logger.Debug("Deleting runtime with ID", "id", runtimeID)

	paramsObj := map[string]any{
		"runtime_id": runtimeID,
	}
	params := []any{paramsObj}

	result, err := rpcsend.Call("/runtime_rpc/delete_runtimes", params, c.Logger, c.Verbosity)
	if err != nil {
		return "", err
	}

	return result, nil
}

// DeleteRuntimesByResource deletes runtimes by resource information
func (c *RuntimeClient) DeleteRuntimesByResource(clusterName string, resourceId string) (string, error) {
	c.Logger.Debug("Deleting runtimes with resource information", "cluster_name", clusterName, "resource_id", resourceId)

	params := []any{}
	if clusterName != "" || resourceId != "" {
		paramsObj := map[string]any{}
		if clusterName != "" {
			paramsObj["cluster_name"] = clusterName
		}
		if resourceId != "" {
			paramsObj["resource_id"] = resourceId
		}
		params = []any{paramsObj}
	}

	result, err := rpcsend.Call("/runtime_rpc/delete_runtimes", params, c.Logger, c.Verbosity)
	if err != nil {
		return "", err
	}

	return result, nil
}
