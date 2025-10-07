/*
 * user_store.go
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
	"time"

	"github.com/imulab/go-scim/pkg/v2/crud"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/imulab/go-scim/pkg/v2/spec"
)

type UserStore struct {
	db                 *sql.DB
	provider           string
	username           string
	queryResourceCache *ResourceCache
	mkhomedir          bool
}

// Raw returns a pointer to the underlying SQL database.
func (s *UserStore) Raw() *sql.DB {
	return s.db
}

// Clear drops all user records from the database.
func (s *UserStore) Clear(ctx context.Context) error {
	s.queryResourceCache.Clear()
	_, err := s.db.ExecContext(ctx, `DELETE FROM licensed_users`)
	return err
}

func (s *UserStore) Insert(ctx context.Context, resource *prop.Resource) error {
	s.queryResourceCache.Clear()
	u, err := newUserFromResource(resource)
	if err != nil {
		return err
	}
	var id string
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

	// check for duplicate user_id
	var existingId int
	var migrate bool
	var posixName string
	err = tx.QueryRowContext(ctx, `
	SELECT id, posix_name FROM licensed_users WHERE user_id = $1`, u.UserID).Scan(&existingId, &posixName)
	if err == nil {
		slog.Debug("Found existing user", "uid", u.UserID, "posix_name",
			posixName)
		if posixName == u.POSIXName {
			// We are in a migration path
			// We need to update the existing database entry instead of creating a new one
			migrate = true
			id = strconv.Itoa(existingId)
		} else {
			return &RetryError{Err: fmt.Errorf("duplicate user_id %d with different posix_name: existing=%s, new=%s", u.UserID, posixName, u.POSIXName)}
		}
	} else if !errors.Is(err, sql.ErrNoRows) {
		return translateInsertError(err)
	}

	if migrate {
		_, err = tx.ExecContext(ctx, `
		UPDATE licensed_users
		SET
			user_name = $1,
			active = $2,
			is_admin = $3,
			user_id = $4,
			email = $5,
			posix_name = $6,
			display_name = $7,
			shadow = $8,
			version = $9,
			homedir = $10
		WHERE
			id = $11`, u.UserName, u.Active, u.Admin, u.UserID, u.Email, u.POSIXName,
			u.DisplayName, u.Password, u.Version, u.HomeDirectory, id)
		if err != nil {
			return err
		}
	} else {
		// pgx does not support LastInsertId() so we scan the RETURNING clause
		// with QueryRowContext instead.
		err = tx.QueryRowContext(ctx, `
INSERT INTO licensed_users
  (user_name,
	active,
  locked,
  last_sign_in,
  is_admin,
  user_id,
  email,
  posix_name,
  display_name,
  shadow,
	homedir)
VALUES
  ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11)
RETURNING id`,
			u.UserName, u.Active, u.Locked, "",
			u.Admin, u.UserID, u.Email, u.POSIXName, u.DisplayName,
			u.Password, u.HomeDirectory).Scan(&id)
		if err != nil {
			return translateInsertError(err)
		}
	}
	if s.mkhomedir {
		err = CreateHomeDirectory(u.HomeDirectory, int(u.UserID),
			int(u.UserID))
		if err != nil {
			return err
		}
	}
	err = tx.Commit()
	if err != nil {
		return translateInsertError(err)
	}

	// Update the contents of the resource pointer to reflect the current
	// state of the database. We need a separate query here because the
	// RETURNING clause does not account for updates made by the triggers we
	// use.
	written, err := s.Get(ctx, id, nil)
	if err != nil {
		return err
	}
	*resource = *written
	return nil
}

func (s *UserStore) Get(ctx context.Context, id string, _ *crud.Projection) (*prop.Resource, error) {
	var u sqlUser
	var created string
	var lastModified string
	var homeDirOrNull sql.NullString
	err := s.db.QueryRowContext(ctx, `
SELECT
	id,
	created,
	last_modified,
	version,
	user_name,
	display_name,
	active = '1',
	locked = '1',
	last_sign_in,
	is_admin,
	user_id,
	shadow,
	posix_name,
	email,
	homedir
FROM
  licensed_users
WHERE id = $1`, id).
		Scan(&u.ID, &created, &lastModified, &u.Version,
			&u.UserName, &u.DisplayName, &u.Active, &u.Locked, &u.LastSignIn, &u.Admin,
			&u.UserID, &u.Password, &u.POSIXName, &u.Email, &homeDirOrNull)
	if errors.Is(err, sql.ErrNoRows) {
		return nil, fmt.Errorf("%w: user %s not found", spec.ErrNotFound, id)
	}
	u.CreatedInt, u.LastModifiedInt, err = parseTimestamps(created,
		lastModified)
	if err != nil {
		return nil, err
	}
	// In rare cases, the homedir can be null so just use the empty string
	if homeDirOrNull.Valid {
		u.HomeDirectory = homeDirOrNull.String
	} else {
		u.HomeDirectory = ""
	}

	// Load user groups
	groups, err := s.loadUserGroups(ctx, id)
	if err != nil {
		return nil, fmt.Errorf("failed to load user groups: %w", err)
	}
	u.Groups = groups

	return u.Resource()
}

func (s *UserStore) Count(ctx context.Context, filter string) (int, error) {

	if count, ok := s.queryResourceCache.GetCount(filter); ok {
		return count, nil
	}

	// Unfortunately, go-scim likes to count up the total results in a
	// separate database query. This seems pretty silly but I guess we have
	// to implement it.
	count := 0
	if len(filter) == 0 { // Fast path.
		err := s.db.QueryRowContext(ctx,
			`SELECT count(*) FROM licensed_users`).Scan(&count)
		if err == nil {
			s.queryResourceCache.SetCount(filter, count)
		}
		return count, err
	}

	queryString := `
SELECT
	id,
	created,
	last_modified,
	version,
	user_name,
	display_name,
	active = '1',
	locked = '1',
	last_sign_in,
	is_admin,
	user_id,
	shadow,
	posix_name,
	homedir,
	email
FROM
	licensed_users`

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
	var u sqlUser
	var created string
	var lastModified string
	var homeDirOrNull sql.NullString
	for rows.Next() {
		err = rows.Scan(&u.ID, &created, &lastModified, &u.Version,
			&u.UserName, &u.DisplayName, &u.Active, &u.Locked, &u.LastSignIn, &u.Admin,
			&u.UserID, &u.Password, &u.POSIXName, &homeDirOrNull, &u.Email)
		if err != nil {
			return count, err
		}
		u.CreatedInt, u.LastModifiedInt, err = parseTimestamps(created,
			lastModified)
		if err != nil {
			return count, err
		}
		// In rare cases, the homedir can be null so just use the empty string
		if homeDirOrNull.Valid {
			u.HomeDirectory = homeDirOrNull.String
		} else {
			u.HomeDirectory = ""
		}

		// Load user groups
		groups, err := s.loadUserGroups(ctx, u.ID)
		if err != nil {
			return count, fmt.Errorf("failed to load user groups for user %s: %w", u.ID, err)
		}
		u.Groups = groups

		r, err := u.Resource()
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

func (s *UserStore) Replace(ctx context.Context, ref *prop.Resource, replacement *prop.Resource) error {
	s.queryResourceCache.Clear()
	current, err := newUserFromResource(ref)
	if err != nil {
		return err
	}
	update, err := newUserFromResource(replacement)
	if err != nil {
		return err
	}
	tx, err := s.db.BeginTx(ctx, nil)
	if err != nil {
		return err
	}
	defer tx.Rollback()
	var version string
	// This initial query checks for version mismatches (due to racing
	// replacement operations), but that could be accomplished using WHERE
	// version = ? in a later query. Its true purpose is to grab the ID
	// column, which we don't otherwise have.
	err = tx.QueryRowContext(ctx,
		`SELECT version FROM licensed_users WHERE id = $1`,
		current.ID).
		Scan(&version)
	if errors.Is(err, sql.ErrNoRows) {
		return fmt.Errorf("%w: user not found", spec.ErrNotFound)
	}
	if err != nil {
		return err
	}
	if version != current.Version {
		return fmt.Errorf("%w: user update conflict", spec.ErrConflict)
	}

	if update.POSIXName == "" {
		update.POSIXName = current.POSIXName
	}
	if update.HomeDirectory == "" {
		update.HomeDirectory = current.HomeDirectory
	}

	// Check for duplicate user_id
	var user_name string
	err = tx.QueryRowContext(ctx, `
	SELECT user_name FROM licensed_users where user_id = $1 and posix_name != $2`, update.UserID, current.POSIXName).Scan(&user_name)
	if err != nil && !errors.Is(err, sql.ErrNoRows) {
		return err
	}
	if user_name != "" {
		return fmt.Errorf("%w: User %s has user_id %d", spec.ErrUniqueness, user_name, update.UserID)
	}

	_, err = tx.ExecContext(ctx, `
UPDATE licensed_users
SET
	user_name = $1,
	active = $2,
	locked = $3,
	last_sign_in = $4,
	is_admin = $5,
	user_id = $6,
	email = $7,
	posix_name = $8,
	display_name = $9,
	shadow = $10,
	version = $11,
	homedir = $12
WHERE
	id = $13`, update.UserName, update.Active, update.Locked, update.LastSignIn, update.Admin, update.UserID, update.Email, update.POSIXName,
		update.DisplayName, update.Password, update.Version, update.HomeDirectory, current.ID)
	if err != nil {
		return err
	}
	if s.mkhomedir && update.HomeDirectory != current.HomeDirectory {
		err = RenameHomeDirectory(current.HomeDirectory,
			update.HomeDirectory)
		if err != nil {
			return err
		}
	}
	if err = tx.Commit(); err != nil {
		return err
	}
	// Update the contents of the replacement resource pointer to reflect
	// the current state of the database. Again, we need a separate query
	// here because the RETURNING clause does not account for updates made
	// by the triggers we use.
	written, err := s.Get(ctx, current.ID, nil)
	if err != nil {
		return err
	}
	*replacement = *written
	return nil
}

func (s *UserStore) Delete(ctx context.Context, resource *prop.Resource) error {
	s.queryResourceCache.Clear()
	u, err := newUserFromResource(resource)
	if err != nil {
		return err
	}

	if !u.Locked {
		return fmt.Errorf("%w: user %s is not locked", spec.ErrInvalidValue, u.UserName)
	}

	_, err = s.db.ExecContext(ctx,
		`DELETE FROM vscode_state WHERE  user_id = $1`, u.UserID)

	if err != nil {
		return err
	}

	_, err = s.db.ExecContext(ctx,
		`DELETE FROM licensed_users WHERE user_id = $1`, u.UserID)

	return err
}

func (s *UserStore) Query(ctx context.Context, filter string, sort *crud.Sort, pagination *crud.Pagination, _ *crud.Projection) ([]*prop.Resource, error) {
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

	queryString := `
SELECT 
	id,
	created,
	last_modified,
	version,
	user_name,
	display_name,
	active = '1',
	locked = '1',
	last_sign_in,
	is_admin,
	user_id,
	shadow,
	posix_name,
	email,
	homedir
FROM
	licensed_users
`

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
	var u sqlUser
	var created string
	var lastModified string
	var homeDirOrNull sql.NullString
	for rows.Next() {
		err = rows.Scan(&u.ID, &created, &lastModified, &u.Version,
			&u.UserName, &u.DisplayName, &u.Active, &u.Locked, &u.LastSignIn, &u.Admin,
			&u.UserID, &u.Password, &u.POSIXName, &u.Email, &homeDirOrNull)
		if err != nil {
			return nil, err
		}
		u.CreatedInt, u.LastModifiedInt, err = parseTimestamps(created,
			lastModified)
		if err != nil {
			return nil, err
		}
		// In rare cases, the homedir can be null so just use the empty string
		if homeDirOrNull.Valid {
			u.HomeDirectory = homeDirOrNull.String
		} else {
			u.HomeDirectory = ""
		}

		// Load user groups
		groups, err := s.loadUserGroups(ctx, u.ID)
		if err != nil {
			return nil, fmt.Errorf("failed to load user groups for user %s: %w", u.ID, err)
		}
		u.Groups = groups

		r, err := u.Resource()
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

func parseTimestamps(created, modified string) (int64, int64, error) {
	ctime, err := time.Parse(time.RFC3339Nano, created)
	if err != nil {
		return 0, 0, err
	}
	mtime, err := time.Parse(time.RFC3339Nano, modified)
	if err != nil {
		return 0, 0, err
	}
	return ctime.Unix(), mtime.Unix(), nil
}

// loadUserGroups loads all groups that a user belongs to
func (s *UserStore) loadUserGroups(ctx context.Context, userID string) ([]UserGroup, error) {
	const query = `
		SELECT g.uuid, g.display_name
		FROM groups g
		JOIN groups_licensed_users glu ON g.id = glu.group_id
		WHERE glu.user_id = $1
		ORDER BY g.display_name`

	rows, err := s.db.QueryContext(ctx, query, userID)
	if err != nil {
		return nil, fmt.Errorf("failed to query user groups: %w", err)
	}
	defer rows.Close()

	var groups []UserGroup
	for rows.Next() {
		var groupUUID, displayName string
		if err := rows.Scan(&groupUUID, &displayName); err != nil {
			return nil, fmt.Errorf("failed to scan group row: %w", err)
		}

		group := UserGroup{
			Value:   groupUUID,
			Ref:     groupResourceType.Endpoint() + "/" + groupUUID,
			Display: displayName,
			Type:    "direct", // All memberships are direct in our implementation
		}
		groups = append(groups, group)
	}

	if err := rows.Err(); err != nil {
		return nil, fmt.Errorf("error iterating over group rows: %w", err)
	}

	return groups, nil
}
