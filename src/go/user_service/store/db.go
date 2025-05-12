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
	"log/slog"
	"os"
	"regexp"
	"strconv"
	"time"

	"github.com/imulab/go-scim/pkg/v2/crud"
	"github.com/imulab/go-scim/pkg/v2/facade"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/imulab/go-scim/pkg/v2/spec"
	"github.com/jackc/pgx/v5/pgconn"
	_ "github.com/jackc/pgx/v5/stdlib"
	"github.com/mattn/go-sqlite3"
	_ "github.com/mattn/go-sqlite3"

	"github.com/rstudio/rstudio-pro/src/go/common"
)

type RetryError struct {
	Err error
}

func (e *RetryError) Error() string {
	return fmt.Sprintf("retry: %s", e.Err.Error())
}

const (
	errCodeNotSerializable = "40001"
)

// TODO: Do we need to store password, locale, externalId, groups?
type sqlUser struct {
	ID      string `scim:"id"`
	Version string `scim:"meta.version"`
	// This will be whatever we get from the IdP, which is usually (but not
	// always) an email. Workbench currently writes into the licensed_users
	// table the user_name value provided by the IdP, so that's what we must
	// do to match entries. It's possible this can cause issues at some
	// layer that expect the user_name to also be a valid POSIX username.
	// See: https://github.com/rstudio/rstudio-pro/issues/2714
	UserName string `scim:"userName"`
	// The email attribute is handled manually in the Resource() and newUserFromResource() methods.
	// This is because optional complex attributes with a filtered path can't be captured by the facade.
	Email string
	// DisplayName can be used to construct a meaningful GECOS field.
	DisplayName *string `scim:"displayName"`
	// Active is equivalent to "not locked" for Workbench.
	Active bool `scim:"active"`
	// These are custom attributes for Workbench.
	Admin         bool   `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:admin"`
	UserID        int64  `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:posixUserId"`
	POSIXName     string `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:posixUserName"`
	Password      string `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:shadowPassword"`
	HomeDirectory string `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:homeDirectory"`
	Locked        bool   `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:locked"`
	LastSignIn    string `scim:"urn:rstudio:params:scim:schemas:extension:workbench:1.0:User:lastSignIn"`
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

	// We need to extract the email from the emails attribute. The email
	// is not captured by the facade because optional attributes that are using
	// a filtered path will cause the import to panic.
	nav := r.Navigator()
	if nav.Dot("emails").HasError() {
		return nil, nav.Error()
	}
	if !nav.Current().IsUnassigned() {
		nav.ForEachChild(func(index int, child prop.Property) error {
			emailMap, ok := child.Raw().(map[string]interface{})
			if ok {
				if emailMap["primary"] == true && emailMap["type"] == "work" {
					email, ok := emailMap["value"].(string)
					if ok {
						u.Email = email
					}
				}
			}
			return nil
		})
	}

	return &u, nil
}

func translateInsertError(err error) error {
	// An error with code 40001 indicates a serialization failure, which
	// means another transaction was already in progress. We should retry
	// the operation. We also need to check for SQLITE_BUSY_SNAPSHOT, which
	// is the sqlite3 equivalent.
	if pgerr, ok := err.(*pgconn.PgError); ok && pgerr.Code == errCodeNotSerializable {
		return &RetryError{Err: err}
	} else if sqliteErr, ok := err.(sqlite3.Error); ok && sqliteErr.ExtendedCode == sqlite3.ErrBusySnapshot {
		return &RetryError{Err: err}
	}
	return err
}

func getQueryCacheKey(filter string, pgn *crud.Pagination, sort *crud.Sort) string {
	cacheKey := filter
	if pgn != nil {
		cacheKey += strconv.Itoa(pgn.StartIndex) + ":" + strconv.Itoa(pgn.Count)
	}
	if sort != nil {
		cacheKey += sort.By + string(sort.Order)
	}
	return cacheKey
}

func (u *sqlUser) MustResource() *prop.Resource {
	resource, err := u.Resource()
	if err != nil {
		panic(err)
	}
	return resource
}

func (u *sqlUser) Resource() (*prop.Resource, error) {
	resource, err := facade.Export(u, userResourceType)
	if err != nil {
		return nil, err
	}

	nav := resource.Navigator()

	// We need to set the emails attribute manually. The email
	// is not exported by the facade because optional attributes that are using
	// a filtered path will cause the import to panic.
	nav.Retract()
	nav.Retract()
	if u.Email != "" {
		if nav.Dot("emails").HasError() {
			return nil, nav.Error()
		}
		emails := []interface{}{
			map[string]interface{}{
				"type":    "work",
				"value":   u.Email,
				"primary": true,
			},
		}
		if nav.Replace(emails).HasError() {
			return nil, nav.Error()
		}
	}
	nav.Retract()

	// We don't actually store the meta.location attribute in the database,
	// we compute it when requested instead.
	if nav.Dot("meta").HasError() {
		return nil, nav.Error()
	}
	if nav.Dot("location").HasError() {
		return nil, nav.Error()
	}

	location := userResourceType.Endpoint() + "/" + u.ID
	return resource, nav.Replace(location).Error()
}

type Options struct {
	common.DBOptions
	MkHomeDir bool
}

func NewOptions() *Options {
	return &Options{
		DBOptions: *common.NewDBOptions(),
		MkHomeDir: false,
	}
}

func (o *Options) ReadOptionsFromEnv() error {
	o.MkHomeDir = os.Getenv("WORKBENCH_MKHOMEDIR") == "1"
	return o.DBOptions.ReadOptionsFromEnv()
}

type UserStore struct {
	db                 *sql.DB
	provider           string
	username           string
	queryResourceCache *ResourceCache
	dbUpdateListener   *DbUpdateListener
	mkhomedir          bool
}

func NewUserDB(o *Options) (*UserStore, error) {
	var err error
	var conn *sql.DB
	var listener *DbUpdateListener
	store := &UserStore{}
	switch o.Provider {
	case "memory":
		o.Provider = "sqlite"
		conn, err = sql.Open("sqlite3", ":memory:")
	case "sqlite":
		conn, err = sql.Open("sqlite3", o.File)
	case "postgresql":
		conn, err = sql.Open("pgx", o.GetConnectionStr())
		listener = NewDbUpdateListener("licensed_users_updated")
		listener.Listen(conn, func(notification *pgconn.Notification) {
			slog.Debug("Received update from database, clearing user service cache")
			store.queryResourceCache.Clear()
		}, func(err error) {
			slog.Error("Error listening for database updates, disabling user service cache, restart required to re-enable",
				"error", err)
			store.queryResourceCache.Disable()
		})

	default:
		return nil, fmt.Errorf("unsupport database provider: '%s'",
			o.Provider)
	}
	if err != nil {
		return nil, err
	}
	store.db = conn
	store.provider = o.Provider
	store.username = o.Username
	store.queryResourceCache = NewResourceCache()
	store.dbUpdateListener = listener
	store.mkhomedir = o.MkHomeDir
	return store, nil
}

func NewInMemoryUserDB() (*UserStore, error) {
	opt := &Options{
		DBOptions: common.DBOptions{Provider: "memory"},
		MkHomeDir: false,
	}
	return NewUserDB(opt)
}

// Raw returns a pointer to the underlying SQL database.
func (s *UserStore) Raw() *sql.DB {
	return s.db
}

// Bootstrap restores a database to a clean slate and then populates it with
// Workbech's database schema. It is primarily intended for testing.
func (s *UserStore) Bootstrap() error {
	if s.provider == "sqlite" {
		// sqlite can ingest CreateTables.sqlite directly.
		_, err := s.db.Exec(createTablesSqlite)
		return err
	}
	if _, err := s.db.Exec(`DROP SCHEMA public CASCADE`); err != nil {
		return err
	}
	if _, err := s.db.Exec(`CREATE SCHEMA public`); err != nil {
		return err
	}
	if _, err := s.db.Exec(fmt.Sprintf(`GRANT ALL ON SCHEMA public TO %s`,
		s.username)); err != nil {
		return err
	}
	if _, err := s.db.Exec(`GRANT ALL ON SCHEMA public TO public`); err != nil {
		return err
	}
	// pgx doesn't support sending multiple statements in one command so we
	// have to break up CreateTables.postgresql into individual statements.
	// This seems fragile but we do *exactly* the same thing on the C++
	// side, down to the same regular expression -- so it should be
	// consistent in its fragility, at least.
	tx, err := s.db.Begin()
	if err != nil {
		return err
	}
	defer tx.Rollback()
	re := regexp.MustCompile(";[ \\t\\r\\f\\v]*\\n")
	for _, stmt := range re.Split(createTablesPostgres, -1) {
		if _, err := tx.Exec(stmt); err != nil {
			return err
		}
	}
	return tx.Commit()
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
			return &RetryError{Err: fmt.Errorf("duplicate user_id")}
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

var (
	//go:embed CreateTables.sqlite
	createTablesSqlite string

	//go:embed CreateTables.postgresql
	createTablesPostgres string
)
