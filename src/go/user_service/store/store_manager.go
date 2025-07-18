/*
 * store_manager.go
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

package store

import (
	"context"
	"database/sql"

	"github.com/rstudio/rstudio-pro/src/go/common"
)

// StoreManager manages multiple stores (users, groups, etc.) with a shared database connection
type StoreManager struct {
	DB       *sql.DB
	Provider string
	Username string

	UserStore        *UserStore
	GroupStore       *GroupStore
	dbUpdateListener *DbUpdateListener
}

// NewStoreManager creates a new store manager with the given options
func NewStoreManager(options *Options) (*StoreManager, error) {
	// For memory provider, treat it as sqlite for schema operations
	coercedProvider := options.Provider
	if options.Provider == "memory" {
		coercedProvider = "sqlite"
	}

	manager := &StoreManager{
		Provider: coercedProvider,
		Username: options.Username,
	}

	// Create the database connection
	var err error
	if options.Provider == "postgresql" {
		manager.DB, manager.dbUpdateListener, err = CreateDatabaseConnection(
			options,
			"licensed_users_updated", func() {
				manager.UserStore.queryResourceCache.Clear()
				manager.GroupStore.queryResourceCache.Clear()
			}, func(err error) {
				manager.UserStore.queryResourceCache.Disable()
				manager.GroupStore.queryResourceCache.Disable()
			})
	} else {
		manager.DB, _, err = CreateDatabaseConnection(options, "licensed_users_updated", nil, nil)
	}

	if err != nil {
		return nil, err
	}

	// Create individual stores
	manager.UserStore, err = newUserStoreWithConnection(manager.DB, coercedProvider, options)
	if err != nil {
		return nil, err
	}

	manager.GroupStore, err = newGroupStoreWithConnection(manager.DB, coercedProvider, options)
	if err != nil {
		return nil, err
	}

	return manager, nil
}

// InitializeSchema initializes the database schema for all stores
func (sm *StoreManager) InitializeSchema() error {
	return InitializeDatabase(sm.DB, sm.Provider, sm.Username)
}

// Close closes the database connection
func (sm *StoreManager) Close() error {
	return sm.DB.Close()
}

func (sm *StoreManager) Clear(ctx context.Context) error {
	if err := sm.UserStore.Clear(ctx); err != nil {
		return err
	}
	if err := sm.GroupStore.Clear(ctx); err != nil {
		return err
	}
	return nil
}

// newUserStoreWithConnection creates a user store with an existing connection
func newUserStoreWithConnection(conn *sql.DB, coercedProvider string, options *Options) (*UserStore, error) {
	store := &UserStore{}

	store.db = conn
	store.provider = coercedProvider
	store.username = options.Username
	store.queryResourceCache = NewResourceCache()
	store.mkhomedir = options.MkHomeDir

	return store, nil
}

// newGroupStoreWithConnection creates a group store with an existing connection
func newGroupStoreWithConnection(conn *sql.DB, coercedProvider string, options *Options) (*GroupStore, error) {
	store := &GroupStore{}

	store.db = conn
	store.provider = coercedProvider
	store.username = options.Username
	store.queryResourceCache = NewResourceCache()

	return store, nil
}

// NewInMemoryStoreManager creates an in-memory store manager for testing
func NewInMemoryStoreManager() (*StoreManager, error) {
	options := &Options{
		DBOptions: common.DBOptions{Provider: "memory"},
		MkHomeDir: false,
	}
	return NewStoreManager(options)
}
