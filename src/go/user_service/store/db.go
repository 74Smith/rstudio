/*
 * db.go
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
	_ "embed"
	"errors"
	"fmt"
	"os"
	"path"
	"time"

	"github.com/imulab/go-scim/pkg/v2/crud"
	"github.com/imulab/go-scim/pkg/v2/facade"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/imulab/go-scim/pkg/v2/spec"
	_ "github.com/mattn/go-sqlite3"
)

// TODO: Do we need to store password, locale, externalId, groups?
type sqlUser struct {
	ID           int64
	Created      time.Time
	LastModified time.Time
	UID          string `scim:"id"`
	Version      string `scim:"meta.version"`
	// This will be whatever we get from the IdP, which is usually (but not
	// always) an email. Workbench currently writes into the licensed_users
	// table the user_name value provided by the IdP, so that's what we must
	// do to match entries. It's possible this can cause issues at some
	// layer that expect the user_name to also be a valid POSIX username.
	// See: https://github.com/rstudio/rstudio-pro/issues/2714
	UserName string `scim:"userName"`
	// Email is a required field in SCIM's User schema, so we have to keep
	// track of it.
	Email string `scim:"emails[type eq \"work\" and primary eq true].value"`
	// DisplayName can be used to construct a meaningful GECOS field.
	DisplayName *string `scim:"displayName"`
	// Active is equivalent to "not locked" for Workbench.
	Active bool `scim:"active"`
	// These are custom attributes for Workbench.
	Admin     bool   `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:admin"`
	UserID    int64  `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:posixUserId"`
	POSIXName string `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:posixUserName"`
	Password  string `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:shadowPassword"`
	// Handle go-scim's Unix timestamp obsession.
	CreatedInt      int64 `scim:"meta.created"`
	LastModifiedInt int64 `scim:"meta.lastModified"`
}

func newUserFromResource(r *prop.Resource) (*sqlUser, error) {
	var u sqlUser
	err := facade.Import(r, &u)
	if err != nil {
		return nil, fmt.Errorf("facade: %w", err)
	}
	u.Created = time.Unix(u.CreatedInt, 0)
	u.LastModified = time.Unix(u.LastModifiedInt, 0)
	return &u, nil
}

func (u *sqlUser) MustResource() *prop.Resource {
	resource, err := u.Resource()
	if err != nil {
		panic(err)
	}
	return resource
}

func (u *sqlUser) Resource() (*prop.Resource, error) {
	u.CreatedInt = u.Created.Unix()
	u.LastModifiedInt = u.LastModified.Unix()
	resource, err := facade.Export(u, userResourceType)
	if err != nil {
		return nil, err
	}
	// We don't actually store the meta.location attribute in the database,
	// we compute it when requested instead.
	nav := resource.Navigator()
	if nav.Dot("meta").HasError() {
		return nil, nav.Error()
	}
	if nav.Dot("location").HasError() {
		return nil, nav.Error()
	}
	location := userResourceType.Endpoint() + "/" + u.UID
	return resource, nav.Replace(location).Error()
}

type sqlDB struct {
	db *sql.DB
}

//go:embed CreateTables.sqlite
var createTablesSqlite string

func NewUserDB(o *DBOptions) (*sqlDB, error) {
	switch o.Provider {
	case "memory":
		return newSqliteUserDB(":memory:")
	case "sqlite":
		return newSqliteUserDB(path.Join(o.Directory,
			o.Database+".sqlite"))
	case "postgresql":
		return nil, fmt.Errorf("not yet implemented")
	default:
		return nil, fmt.Errorf("unsupport database provider: '%s'",
			o.Provider)
	}
}

func newSqliteUserDB(database string) (*sqlDB, error) {
	createTables := true
	if database != ":memory:" {
		if _, err := os.Stat(database); err == nil {
			createTables = false
		}
	}
	s, err := sql.Open("sqlite3", database)
	if err != nil {
		return nil, err
	}
	if createTables {
		_, err = s.Exec(createTablesSqlite)
		if err != nil {
			return nil, err
		}
	}
	migrate := false
	var version string
	err = s.QueryRow(`SELECT current_version FROM schema_version WHERE release_name = 'SCIM'`).
		Scan(&version)
	if errors.Is(err, sql.ErrNoRows) || version != "1" {
		migrate = true
	}
	if migrate {
		_, err = s.Exec(`
/* Additional user attributes for SCIM. */
CREATE TABLE IF NOT EXISTS licensed_users_ext(
   created DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
   last_modified DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
   email text,
   posix_name text,
   display_name text,
   shadow text,
   uuid text NOT NULL,
   version text NOT NULL,
   id integer NOT NULL,
   FOREIGN KEY (id) REFERENCES licensed_users(id) ON DELETE CASCADE
);

CREATE TRIGGER IF NOT EXISTS licensed_users_modified
  AFTER UPDATE ON licensed_users_ext
BEGIN
  UPDATE
    licensed_users_ext
  SET
    last_modified = CURRENT_TIMESTAMP
  WHERE
    ROWID = new.ROWID;
END;

/* TODO: Index on UUID. */

INSERT INTO schema_version (current_version, release_name) VALUES ('1', 'SCIM');
`)
		if err != nil {
			return nil, err
		}
	}
	return &sqlDB{s}, err
}

func (d *sqlDB) Clear(ctx context.Context) error {
	_, err := d.db.ExecContext(ctx, `DELETE FROM licensed_users`)
	return err
}

func (d *sqlDB) Insert(ctx context.Context, resource *prop.Resource) error {
	u, err := newUserFromResource(resource)
	if err != nil {
		return err
	}
	// Sync the resource input with what we can actually store so that the
	// user sees the right representation.
	*resource = *u.MustResource()
	tx, err := d.db.BeginTx(ctx, nil)
	if err != nil {
		return err
	}
	defer tx.Rollback()
	res, err := tx.ExecContext(ctx,
		`INSERT INTO licensed_users(user_name, locked, last_sign_in, is_admin, user_id) VALUES (?, ?, ?, ?, ?) RETURNING id`,
		u.UserName, !u.Active, time.Unix(0, 0).Format(time.RFC3339),
		u.Admin, u.UserID)
	if err != nil {
		return err
	}
	u.ID, err = res.LastInsertId()
	if err != nil {
		return err
	}
	_, err = tx.ExecContext(ctx,
		`INSERT INTO licensed_users_ext(email, posix_name, display_name, shadow, uuid, version, id) VALUES (?, ?, ?, ?, ?, ?, ?)`,
		u.Email, u.POSIXName, u.DisplayName, u.Password, u.UID,
		u.Version, u.ID)
	if err != nil {
		return err
	}
	return tx.Commit()
}

func (m *sqlDB) Get(ctx context.Context, id string, _ *crud.Projection) (*prop.Resource, error) {
	var u sqlUser
	err := m.db.QueryRowContext(ctx, `
SELECT
  uuid,
  created,
  last_modified,
  version,
  user_name,
  display_name,
  locked = 0,
  is_admin,
  user_id,
  shadow,
  posix_name,
  email
FROM
  licensed_users_ext
INNER JOIN licensed_users USING(id) WHERE uuid = ?`, id).
		Scan(&u.UID, &u.Created, &u.LastModified, &u.Version,
			&u.UserName, &u.DisplayName, &u.Active, &u.Admin,
			&u.UserID, &u.Password, &u.POSIXName, &u.Email)
	if errors.Is(err, sql.ErrNoRows) {
		return nil, fmt.Errorf("%w: user not found", spec.ErrNotFound)
	}
	if err != nil {
		return nil, err
	}
	return u.Resource()
}

func (m *sqlDB) Count(ctx context.Context, filter string) (int, error) {
	// Unfortunately, go-scim likes to count up the total results in a
	// separate database query. This seems pretty silly but I guess we have
	// to implement it.
	count := 0
	if len(filter) == 0 { // Fast path.
		err := m.db.QueryRowContext(ctx,
			`SELECT count() FROM licensed_users`).Scan(&count)
		return count, err
	}
	rows, err := m.db.QueryContext(ctx, `
SELECT
  uuid,
  created,
  last_modified,
  version,
  user_name,
  display_name,
  locked = 0,
  is_admin,
  user_id,
  shadow,
  posix_name,
  email
FROM
  licensed_users_ext
INNER JOIN licensed_users USING(id)`)
	if err != nil {
		return 0, err
	}
	defer rows.Close()
	var u sqlUser
	for rows.Next() {
		err = rows.Scan(&u.UID, &u.Created, &u.LastModified, &u.Version,
			&u.UserName, &u.DisplayName, &u.Active, &u.Admin,
			&u.UserID, &u.Password, &u.POSIXName, &u.Email)
		if err != nil {
			return count, err
		}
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
	return count, rows.Err()
}

func (d *sqlDB) Replace(ctx context.Context, ref *prop.Resource, replacement *prop.Resource) error {
	current, err := newUserFromResource(ref)
	if err != nil {
		return err
	}
	update, err := newUserFromResource(replacement)
	if err != nil {
		return err
	}
	*replacement = *update.MustResource()
	tx, err := d.db.BeginTx(ctx, nil)
	if err != nil {
		return err
	}
	defer tx.Rollback()
	var id int
	var version string
	// This initial query checks for version mismatches (due to racing
	// replacement operations), but that could be accomplished using WHERE
	// version = ? in a later query. Its true purpose is to grab the ID
	// column, which we don't otherwise have.
	tx.QueryRowContext(ctx,
		`SELECT id, version FROM licensed_users_ext WHERE uuid = ?`,
		current.UID).
		Scan(&id, &version)
	if errors.Is(err, sql.ErrNoRows) {
		return fmt.Errorf("%w: user not found", spec.ErrNotFound)
	}
	if err != nil {
		return err
	}
	if version != current.Version {
		return fmt.Errorf("%w: user update conflict", spec.ErrConflict)
	}
	_, err = tx.ExecContext(ctx, `
UPDATE licensed_users
SET
  locked = ?,
  is_admin = ?
WHERE
  id = ?`, !update.Active, update.Admin, id)
	if err != nil {
		return err
	}
	_, err = tx.ExecContext(ctx, `
UPDATE licensed_users_ext
SET
  email = ?,
  posix_name = ?,
  display_name = ?,
  shadow = ?,
  version = ?
WHERE
  uuid = ?`,
		update.Email, update.POSIXName, update.DisplayName,
		update.Password, update.Version, current.UID)
	if err != nil {
		return err
	}
	return tx.Commit()
}

func (m *sqlDB) Delete(ctx context.Context, resource *prop.Resource) error {
	// Let's not.
	return nil
}

func (m *sqlDB) Query(ctx context.Context, filter string, sort *crud.Sort, pagination *crud.Pagination, _ *crud.Projection) ([]*prop.Resource, error) {
	var candidates = make([]*prop.Resource, 0)
	start := 1
	limit := 2147483647 // This is IntMax. Sue me.
	if pagination != nil {
		start = pagination.StartIndex
		limit = pagination.Count
	}
	// This uses window functions for basic pagination in pure SQL.
	rows, err := m.db.QueryContext(ctx, `
SELECT * FROM (
  SELECT
    row_number() OVER ( ORDER BY id ) row_num,
    uuid,
    created,
    last_modified,
    version,
    user_name,
    display_name,
    locked = 0,
    is_admin,
    user_id,
    shadow,
    posix_name,
    email
  FROM
    licensed_users_ext
  INNER JOIN licensed_users USING(id)
) t
WHERE
  row_num >= ?
LIMIT ?`, start, limit)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var u sqlUser
	var row int // Ignored, used for the window function.
	for rows.Next() {
		err = rows.Scan(&row, &u.UID, &u.Created, &u.LastModified,
			&u.Version, &u.UserName, &u.DisplayName, &u.Active,
			&u.Admin, &u.UserID, &u.Password, &u.POSIXName, &u.Email)
		if err != nil {
			return nil, err
		}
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
	if len(candidates) == 0 {
		return candidates, nil
	}
	if sort != nil {
		if err := sort.Sort(candidates); err != nil {
			return nil, err
		}
	}
	return candidates, nil
}
