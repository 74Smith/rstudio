/*
 * group_store.go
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
	"errors"
	"fmt"
	"log/slog"
	"strconv"
	"strings"

	"github.com/google/uuid"
	"github.com/imulab/go-scim/pkg/v2/crud"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/imulab/go-scim/pkg/v2/spec"
)

// SQL query constants to reduce duplication
const (
	querySelectGroup = `
		SELECT id, gid, name, uuid, created, last_modified, version, display_name
		FROM groups
		WHERE uuid = $1`

	querySelectGroupMembers = `
		SELECT glu.user_id, COALESCE(glu.display, lu.display_name, ''), lu.posix_name as posix_user_name FROM groups_licensed_users glu
		JOIN licensed_users lu ON glu.user_id = lu.id
		WHERE glu.group_id = $1
		ORDER BY lu.user_name`

	querySelectAllGroups = `
		SELECT id, gid, name, uuid, created, last_modified, version, display_name
		FROM groups`

	queryCheckDuplicateGroup = `
		SELECT id
		FROM groups
		WHERE gid = $1 OR name = $2 OR display_name = $3`

	queryCheckDuplicateGroupExcludeCurrent = `
		SELECT id
		FROM groups
		WHERE (gid = $1 OR name = $2 OR display_name = $3) AND uuid != $4`

	queryInsertGroup = `
		INSERT INTO groups (gid, name, uuid, display_name)
		VALUES ($1, $2, $3, $4)
		RETURNING id`

	queryUpdateGroup = `
		UPDATE groups
		SET gid = $1, name = $2, display_name = $3
		WHERE uuid = $4`

	querySelectUserById = `
		SELECT id
		FROM licensed_users
		WHERE id = $1`

	queryInsertGroupMember = `
		INSERT INTO groups_licensed_users (user_id, group_id, display)
		VALUES ($1, $2, $3)`

	queryDeleteGroupMembers = `
		DELETE FROM groups_licensed_users
		WHERE group_id = $1`

	queryDeleteGroup = `
		DELETE FROM groups
		WHERE uuid = $1`

	queryCountGroups = `
		SELECT count(*)
		FROM groups`

	querySelectGroupVersion = `
		SELECT version, id
		FROM groups
		WHERE uuid = $1`
)

type GroupStore struct {
	db                 *sql.DB
	provider           string
	username           string
	queryResourceCache *ResourceCache
}

// Clear drops all group records from the database.
func (s *GroupStore) Clear(ctx context.Context) error {
	s.queryResourceCache.Clear()
	_, err := s.db.ExecContext(ctx, `DELETE FROM groups`)
	return err
}

// Insert creates a new group in the database.
func (s *GroupStore) Insert(ctx context.Context, resource *prop.Resource) error {
	s.queryResourceCache.Clear()
	g, err := newGroupFromResource(resource)
	if err != nil {
		return err
	}

	var internalId int64
	txOptions := sql.TxOptions{}
	// if we're using postgres, we need to set the isolation level to serializable
	if s.provider == "postgresql" {
		txOptions = sql.TxOptions{Isolation: sql.LevelSerializable}
	}
	tx, err := s.db.BeginTx(ctx, &txOptions)
	if err != nil {
		return translateInsertError(err)
	}
	defer tx.Rollback()

	// Check for duplicate gid, name or displayName
	var existingId int64
	err = tx.QueryRowContext(ctx, queryCheckDuplicateGroup, g.GroupID, g.POSIXName, g.DisplayName).Scan(&existingId)
	if err == nil {
		// Group already exists
		return fmt.Errorf("%w: group with gid %d, name %s, or displayName %s already exists",
			spec.ErrUniqueness, g.GroupID, g.POSIXName, g.DisplayName)
	} else if !errors.Is(err, sql.ErrNoRows) {
		return translateInsertError(err)
	}

	// Insert the new group
	groupUUID := uuid.New().String()
	err = tx.QueryRowContext(ctx, queryInsertGroup, g.GroupID, g.POSIXName, groupUUID, g.DisplayName).Scan(&internalId)
	if err != nil {
		return translateInsertError(err)
	}

	// Handle group membership if there are members
	if len(g.Members) > 0 {
		err = s.addGroupMembers(ctx, tx, int(internalId), g.Members, g.POSIXName)
		if err != nil {
			return err
		}
	}

	err = tx.Commit()
	if err != nil {
		return translateInsertError(err)
	}

	// Update the contents of the resource pointer to reflect the current
	// state of the database. We need a separate query here to get the
	// complete resource with timestamps set by database defaults.
	// Use the UUID as the external ID
	written, err := s.Get(ctx, groupUUID, nil)
	if err != nil {
		return err
	}
	*resource = *written
	return nil
}

// Get retrieves a group by ID.
func (s *GroupStore) Get(ctx context.Context, id string, _ *crud.Projection) (*prop.Resource, error) {
	var g sqlGroup
	var created string
	var lastModified string
	var uuid string
	var internalId int64

	// Query the main group information using UUID
	err := s.db.QueryRowContext(ctx, querySelectGroup, id).
		Scan(&internalId, &g.GroupID, &g.POSIXName, &uuid, &created, &lastModified, &g.Version, &g.DisplayName)

	if errors.Is(err, sql.ErrNoRows) {
		return nil, fmt.Errorf("%w: group %s not found", spec.ErrNotFound, id)
	}
	if err != nil {
		return nil, err
	}

	// Set the ID to the UUID for external representation
	g.ID = uuid

	// Parse timestamps
	g.CreatedInt, g.LastModifiedInt, err = parseTimestamps(created, lastModified)
	if err != nil {
		return nil, err
	}

	// Load group members using the internal database ID
	members, err := s.loadGroupMembers(ctx, strconv.FormatInt(internalId, 10))
	if err != nil {
		return nil, err
	}

	g.Members = members
	return g.Resource()
}

// Count returns the number of groups matching the filter.
func (s *GroupStore) Count(ctx context.Context, filter string) (int, error) {

	if count, ok := s.queryResourceCache.GetCount(filter); ok {
		return count, nil
	}

	// Unfortunately, go-scim likes to count up the total results in a
	// separate database query. This seems pretty silly but I guess we have
	// to implement it.
	count := 0
	if len(filter) == 0 { // Fast path.
		err := s.db.QueryRowContext(ctx, queryCountGroups).Scan(&count)
		if err == nil {
			s.queryResourceCache.SetCount(filter, count)
		}
		return count, err
	}

	queryString := querySelectAllGroups

	// See if we can optimize
	queryClause, ok := OptimizeQuery(filter)
	if ok {
		queryString += " WHERE " + queryClause
	}

	rows, err := s.db.QueryContext(ctx, queryString)
	if err != nil {
		return 0, err
	}
	defer rows.Close()
	var g sqlGroup
	var created string
	var lastModified string
	var uuid string
	var internalId int64
	for rows.Next() {
		err = rows.Scan(&internalId, &g.GroupID, &g.POSIXName, &uuid, &created, &lastModified, &g.Version, &g.DisplayName)
		if err != nil {
			return count, err
		}

		// Set the ID to the UUID for external representation
		g.ID = uuid

		// Parse timestamps
		g.CreatedInt, g.LastModifiedInt, err = parseTimestamps(created, lastModified)
		if err != nil {
			return count, err
		}

		// Load group members for this group using internal ID
		members, err := s.loadGroupMembers(ctx, strconv.FormatInt(internalId, 10))
		if err != nil {
			return count, err
		}

		g.Members = members
		r, err := g.Resource()
		if err != nil {
			return count, err
		}
		// TODO: Obviously it would be much faster if we could evaluate
		// the filter in the DB itself.
		ok, err := crud.Evaluate(r, filter)
		if ok {
			count++
		}
		if err != nil {
			return count, err
		}
	}
	if rows.Err() == nil {
		s.queryResourceCache.SetCount(filter, count)
	}
	return count, rows.Err()
}

// Replace updates an existing group.
func (s *GroupStore) Replace(ctx context.Context, ref *prop.Resource, replacement *prop.Resource) error {
	s.queryResourceCache.Clear()
	current, err := newGroupFromResource(ref)
	if err != nil {
		return err
	}
	update, err := newGroupFromResource(replacement)
	if err != nil {
		return err
	}

	txOptions := sql.TxOptions{}
	// if we're using postgres, we need to set the isolation level to serializable
	if s.provider == "postgresql" {
		txOptions = sql.TxOptions{Isolation: sql.LevelSerializable}
	}
	tx, err := s.db.BeginTx(ctx, &txOptions)
	if err != nil {
		return err
	}
	defer tx.Rollback()

	var version string
	var internalId int64
	// This initial query checks for version mismatches (due to racing
	// replacement operations), but that could be accomplished using WHERE
	// version = ? in a later query. Its true purpose is to grab the internal ID
	// column, which we need for foreign key references.
	err = tx.QueryRowContext(ctx, querySelectGroupVersion, current.ID).Scan(&version, &internalId)
	if errors.Is(err, sql.ErrNoRows) {
		return fmt.Errorf("%w: group not found", spec.ErrNotFound)
	}
	if err != nil {
		return err
	}
	if version != current.Version {
		return fmt.Errorf("%w: group update conflict", spec.ErrConflict)
	}

	// Check for duplicate gid, name or displayName (but exclude the current group by UUID)
	var existingId int64
	err = tx.QueryRowContext(ctx, queryCheckDuplicateGroupExcludeCurrent, update.GroupID, update.POSIXName, update.DisplayName, current.ID).Scan(&existingId)
	if err == nil {
		// Another group with the same gid, name or displayName exists
		return fmt.Errorf("%w: group with gid %d, name %s, or displayName %s already exists",
			spec.ErrUniqueness, update.GroupID, update.POSIXName, update.DisplayName)
	} else if !errors.Is(err, sql.ErrNoRows) {
		return err
	}

	// Update the group using UUID
	_, err = tx.ExecContext(ctx, queryUpdateGroup, update.GroupID, update.POSIXName, update.DisplayName, current.ID)
	if err != nil {
		return err
	}

	// Handle group membership updates
	// First, remove all current memberships using internal ID
	_, err = tx.ExecContext(ctx, queryDeleteGroupMembers, internalId)
	if err != nil {
		return err
	}

	// Then add the new memberships using internal ID
	if len(update.Members) > 0 {
		err = s.addGroupMembers(ctx, tx, int(internalId), update.Members, update.POSIXName)
		if err != nil {
			return err
		}
	}

	if err = tx.Commit(); err != nil {
		return err
	}

	// Update the contents of the replacement resource pointer to reflect
	// the current state of the database. We need a separate query here
	// to get the complete resource with all computed fields.
	written, err := s.Get(ctx, current.ID, nil)
	if err != nil {
		return err
	}
	*replacement = *written
	return nil
}

// Delete removes a group from the database.
func (s *GroupStore) Delete(ctx context.Context, resource *prop.Resource) error {
	s.queryResourceCache.Clear()
	g, err := newGroupFromResource(resource)
	if err != nil {
		return err
	}

	// Delete the group - cascade deletion will handle group memberships
	_, err = s.db.ExecContext(ctx, queryDeleteGroup, g.ID)

	return err
}

// Query returns groups matching the filter.
func (s *GroupStore) Query(ctx context.Context, filter string, sort *crud.Sort, pagination *crud.Pagination, _ *crud.Projection) ([]*prop.Resource, error) {
	var candidates = make([]*prop.Resource, 0)
	start := 1
	limit := 2147483647 // This is IntMax. Sue me.
	if pagination != nil {
		start = pagination.StartIndex
		limit = pagination.Count
	}

	cacheKey := getQueryCacheKey(filter, pagination, sort)
	if resources, ok := s.queryResourceCache.GetResources(cacheKey); ok {
		if sort != nil {
			if err := sort.Sort(resources); err != nil {
				return nil, err
			}
		}
		return resources, nil
	}

	queryString := querySelectAllGroups

	// See if we can optimize
	queryClause, ok := OptimizeQuery(filter)
	if ok {
		queryString += " WHERE " + queryClause
	}
	queryString += " ORDER BY id"

	rows, err := s.db.QueryContext(ctx, queryString)
	if err != nil {
		return nil, err
	}
	defer rows.Close()

	var g sqlGroup
	var created string
	var lastModified string
	var uuid string
	var internalId int64
	for rows.Next() {
		err = rows.Scan(&internalId, &g.GroupID, &g.POSIXName, &uuid, &created, &lastModified, &g.Version, &g.DisplayName)
		if err != nil {
			return nil, err
		}

		// Set the ID to the UUID for external representation
		g.ID = uuid

		// Parse timestamps
		g.CreatedInt, g.LastModifiedInt, err = parseTimestamps(created, lastModified)
		if err != nil {
			return nil, err
		}

		// Load group members for this group using internal ID
		members, err := s.loadGroupMembers(ctx, strconv.FormatInt(internalId, 10))
		if err != nil {
			return nil, err
		}

		g.Members = members
		r, err := g.Resource()
		if err != nil {
			return nil, err
		}
		if filter == "" {
			candidates = append(candidates, r)
			continue
		}
		// TODO: Obviously it would be much faster if we could evaluate
		// the filter in the DB itself.
		ok, err := crud.Evaluate(r, filter)
		if ok {
			candidates = append(candidates, r)
		}
		if err != nil {
			return nil, err
		}
	}
	if err = rows.Err(); err != nil {
		return nil, err
	}
	if len(candidates) > 1 && sort != nil {
		if err := sort.Sort(candidates); err != nil {
			return nil, err
		}
	}
	if len(candidates) > limit {
		candidates = candidates[start-1 : start+limit-1]
	}
	s.queryResourceCache.SetResources(cacheKey, candidates)
	return candidates, nil
}

// loadGroupMembers loads the members for a given group ID
func (s *GroupStore) loadGroupMembers(ctx context.Context, groupID string) ([]GroupMember, error) {
	rows, err := s.db.QueryContext(ctx, querySelectGroupMembers, groupID)
	if err != nil {
		return nil, err
	}
	defer rows.Close()

	var members []GroupMember
	for rows.Next() {
		var member GroupMember
		err := rows.Scan(&member.Value, &member.Display, &member.PosixUserName)
		if err != nil {
			return nil, err
		}

		// set the reference
		member.Ref = userResourceType.Endpoint() + "/" + member.Value

		members = append(members, member)
	}
	return members, rows.Err()
}

// addGroupMembers adds members to a group within a transaction
func (s *GroupStore) addGroupMembers(ctx context.Context, tx *sql.Tx, groupID int, members []GroupMember, groupName string) error {
	// Track which user IDs we've already added to avoid duplicates
	addedMembers := make(map[string]bool)

	for _, member := range members {
		// Skip if we've already added this member
		if addedMembers[member.Value] {
			slog.Debug("Skipping duplicate group member",
				"group_name", groupName,
				"member_id", member.Value,
				"member_display", member.Display,
			)
			continue
		}

		// Check if the user exists in licensed_users
		var userID int
		err := tx.QueryRowContext(ctx, querySelectUserById, member.Value).Scan(&userID)
		if err != nil {
			if errors.Is(err, sql.ErrNoRows) {
				// User doesn't exist in licensed_users, log a debug message
				slog.Debug("Skipping non-existent group member",
					"group_name", groupName,
					"member_id", member.Value,
					"member_display", member.Display,
				)
				continue
			}
			return err
		}

		// Add the user to the group with display name (or NULL if empty)
		var displayValue interface{}
		if member.Display != "" {
			displayValue = member.Display
		} else {
			displayValue = nil
		}
		_, err = tx.ExecContext(ctx, queryInsertGroupMember, userID, groupID, displayValue)
		if err != nil {
			errMsg := strings.ToLower(err.Error())
			if strings.Contains(errMsg, "unique constraint") {
				slog.Debug("Skipping duplicate group member",
					"group_name", groupName,
					"member_id", member.Value,
					"member_display", member.Display,
				)
				continue
			}
			return err
		}

		// Mark this member as added
		addedMembers[member.Value] = true
	}
	return nil
}
