/*
 * filters.go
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

package api

import (
	"context"
	"database/sql"
	"log"
	"os/user"
	"time"

	"fmt"
	"math"
	"os"
	"strconv"
	"strings"
	"sync"

	"github.com/imulab/go-scim/pkg/v2/db"
	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/imulab/go-scim/pkg/v2/service/filter"
	"github.com/imulab/go-scim/pkg/v2/spec"
	store "github.com/rstudio/rstudio-pro/src/go/user_service/store"
)

const (
	defaultMinUserId = 1000
	maxUserId        = math.MaxInt32
)

var (
	homeDirRoot     = os.Getenv("WORKBENCH_USER_SERVICE_HOME_DIR_ROOT")
	uidMu           sync.Mutex
	ErrLicenseLimit = &spec.Error{Status: 403, Type: "limitReached"}
)

type workbenchAttributes struct {
	UserId        int64
	POSIXName     string
	HomeDirectory string
}

// WorkbenchFilter assigns and updates attributes from the Workbench user
// extension. It generates valid POSIX usernames and IDs (if required) and
// enforces their uniqueness on the local system.
func WorkbenchFilter(db db.DB) filter.ByResource {
	// The minimum UID to use for new users. This is configurable so that
	// we can avoid conflicts with existing users on the system. The default
	// is 1000, which is the default for Linux.
	minUserId, err := strconv.Atoi(os.Getenv("WORKBENCH_MIN_USER_ID"))
	if err != nil {
		minUserId = defaultMinUserId
	}
	log.Printf("INFO using a minimum uid of %d", minUserId)
	// find the highest uid in the database
	nextId := minUserId
	max := func(a, b int) int {
		if a > b {
			return a
		}
		return b
	}
	database := getRawDb(db)
	if database != nil {
		var maxDbId int
		err := database.QueryRow("SELECT MAX(user_id) FROM licensed_users").Scan(&maxDbId)
		if err == nil {
			nextId = max(minUserId, maxDbId+1)
		}
	}
	limit, err := strconv.Atoi(os.Getenv("WORKBENCH_NAMED_USER_LIMIT"))
	if err != nil {
		limit = 0
	}
	return &workbenchFilter{nextId, limit, db}
}

func isUserLimitReached(db *sql.DB, limit int) (bool, error) {
	if db == nil {
		return false, nil
	}

	var numActiveUsers int
	yearAgo := time.Now().UTC().AddDate(-1, 0, 0)
	yearAgoStr := yearAgo.Format("2006-01-02 15:04:05.000000Z")

	// The number of active users is the number of users that are not locked and have signed in within the last year, or, if they've never signed in, were created within the last year.
	err := db.QueryRow("SELECT COUNT(*) FROM licensed_users WHERE locked = false AND (last_sign_in > $1 OR (last_sign_in = '' AND created > $1))", yearAgoStr).Scan(&numActiveUsers)
	if err != nil {
		return false, err
	}
	if numActiveUsers >= limit {
		return true, nil
	}

	return false, nil
}

type workbenchFilter struct {
	nextUserId      int
	activeUserLimit int
	db              db.DB
}

func (f *workbenchFilter) Filter(ctx context.Context, resource *prop.Resource) error {
	licenseLimitReached, err := isUserLimitReached(getRawDb(f.db), f.activeUserLimit)
	if err != nil {
		return err
	} else if licenseLimitReached {
		return fmt.Errorf("%w: Unable to provision user, the maximum amount of users for the license has been reached", ErrLicenseLimit)
	}

	var username string
	var id int
	var password string
	nav := resource.Navigator()
	// Grab the password for later if present and encrypted.
	if nav.Dot("password").HasError() {
		return nav.Error()
	}
	if !nav.Current().IsUnassigned() {
		raw, _ := nav.Current().Raw().(string)
		hash, err := GenerateSHA512CryptFromPassword([]byte(raw))
		if err != nil {
			return err
		}
		password = hash
	}
	nav.Retract()
	// Grab the username/email before dropping into the extension schema so
	// we can use it later.
	if nav.Dot("userName").HasError() {
		return nav.Error()
	}
	username, _ = nav.Current().Raw().(string)
	nav.Retract()
	if nav.Dot(store.UserExtURI).HasError() {
		return nav.Error()
	}
	if nav.Dot("admin").HasError() {
		return nav.Error()
	}
	if nav.Current().IsUnassigned() {
		if nav.Replace(false).HasError() {
			return nav.Error()
		}
	}
	nav.Retract()
	// If the user provided one or both of the UID and username, we need to
	// validate them before proceeding, generating a UID if required.
	if nav.Dot("posixUserId").HasError() {
		return nav.Error()
	}
	if !nav.Current().IsUnassigned() {
		id = int(nav.Current().Raw().(int64))
	}
	nav.Retract()
	if nav.Dot("posixUserName").HasError() {
		return nav.Error()
	}
	var posixName string
	if !nav.Current().IsUnassigned() {
		posixName = nav.Current().Raw().(string)
	} else {
		// If none is provided, create a POSIX username by dropping the
		// @domain part of the email. This is what we do in Colorado,
		// and seems like a sensible default. Customers that want to
		// control this themselves will need to map the attribute in
		// their identity provider.
		posixName = strings.Split(username, "@")[0]
	}

	// Enforce uniqueness for posix username. This is tricky because we need to
	// check wether we are in a "migration" path, e.g. there is a local user
	// that already exists with the same posix username. In that case, we
	// need to check if the user is the same as the one we are trying to create.
	// In the case of local users, posix_name will be the same as user_name.
	filter := fmt.Sprintf(store.UserExtURI+":posixUserName eq \"%s\"", posixName)
	queryResult, err := f.db.Query(ctx, filter, nil, nil, nil)
	if err != nil {
		return fmt.Errorf("%w: error checking for existing user: %v", spec.ErrInternal, err)
	}
	existingUser, err := resourceFromQueryResult(queryResult)
	if err != nil {
		return err
	}
	if existingUser != nil {
		existingUserName, err := userNameFromResource(existingUser)
		if err != nil {
			return err
		}
		if existingUserName != posixName {
			return fmt.Errorf("%w: posixUserName '%s' is already taken", spec.ErrUniqueness, posixName)
		}
	}

	nav.Retract()
	id, err = f.uidForUser(posixName, id, ctx)
	if err != nil {
		return err
	}
	if nav.Dot("posixUserId").HasError() {
		return nav.Error()
	}
	if nav.Replace(id).HasError() {
		return nav.Error()
	}
	nav.Retract()
	if nav.Dot("posixUserName").HasError() {
		return nav.Error()
	}
	if nav.Replace(posixName).HasError() {
		return nav.Error()
	}
	nav.Retract()
	// If a home directory was provided use that, otherwise generate one from the root
	// directory and username.
	if nav.Dot("homeDirectory").HasError() {
		return nav.Error()
	}
	// TODO: We could also check for an existing home directory here if
	// we are in a migration path.
	if nav.Current().IsUnassigned() {
		if homeDirRoot == "" {
			homeDirRoot = "/home"
		}
		if nav.Replace(homeDirRoot + "/" + posixName).HasError() {
			return nav.Error()
		}
	}
	homeDirectory := nav.Current().Raw().(string)
	if err := f.checkForHomeDirectoryUniqueness(posixName, homeDirectory); err != nil {
		return err
	}
	nav.Retract()

	if password == "" {
		return nil
	}
	if nav.Dot("shadowPassword").HasError() {
		return nav.Error()
	}
	if nav.Replace(password).HasError() {
		return nav.Error()
	}

	return nil
}

func (f *workbenchFilter) FilterRef(_ context.Context, resource *prop.Resource, current *prop.Resource) error {
	// FilterRef is called when updating a resource, where current is the existing resource and resource is the new resource.
	currentAttrs, err := extractAttributes(current)
	if err != nil {
		return err
	}
	updatedAttrs, err := extractAttributes(resource)
	if err != nil {
		return err
	}

	database := getRawDb(f.db)
	if database != nil {
		var locked bool
		err := database.QueryRowContext(context.Background(), "SELECT locked FROM licensed_users WHERE user_id = $1", currentAttrs.UserId).Scan(&locked)
		if err != nil {
			if err == sql.ErrNoRows {
				return fmt.Errorf("%w: user with id %d not found", spec.ErrNotFound, currentAttrs.UserId)
			}
			return err
		}
		if locked {
			licenseLimitReached, err := isUserLimitReached(database, f.activeUserLimit)
			if err != nil {
				return err
			} else if licenseLimitReached {
				return fmt.Errorf("%w: Unable to unlock user, the maximum amount of users for the license has been reached", ErrLicenseLimit)
			}
		}
	}

	if updatedAttrs.UserId != currentAttrs.UserId {
		// check if the new user id can be used
		_, err := f.uidForUser(updatedAttrs.POSIXName, int(updatedAttrs.UserId), context.Background())
		if err != nil {
			return err
		}
		// We also need to check the database in case the pwb nss module is not configured
		filter := fmt.Sprintf("%s:posixUserName ne \"%s\" and %s:posixUserId eq %d", store.UserExtURI, updatedAttrs.POSIXName, store.UserExtURI, updatedAttrs.UserId)
		count, err := f.db.Count(context.Background(), filter)
		if err != nil {
			return fmt.Errorf("%w: error checking for existing user: %v", spec.ErrInternal, err)
		}
		if count > 0 {
			return fmt.Errorf("%w: user ID %d is already taken", spec.ErrUniqueness, updatedAttrs.UserId)
		}
	}

	if updatedAttrs.POSIXName != currentAttrs.POSIXName {
		// check if the new user name can be used
		u, _ := user.Lookup(updatedAttrs.POSIXName)

		if u != nil {
			existingUid, err := strconv.Atoi(u.Uid)
			if err != nil {
				return fmt.Errorf("%w: error checking for existing user: %v", spec.ErrInternal, err)
			}
			if existingUid != int(updatedAttrs.UserId) {
				return fmt.Errorf("%w: user '%s' already exists with userId %d", spec.ErrUniqueness, updatedAttrs.POSIXName, existingUid)
			}
		}
		// we also need to check the database to ensure that the posix name is unique
		filter := fmt.Sprintf("%s:posixUserName eq \"%s\"", store.UserExtURI, updatedAttrs.POSIXName)
		q, err := f.db.Query(context.Background(), filter, nil, nil, nil)
		if err != nil {
			return fmt.Errorf("%w: error checking for existing user: %v", spec.ErrInternal, err)
		}
		existingUser, err := resourceFromQueryResult(q)
		if err != nil {
			return err
		}
		if existingUser != nil {
			existingUserName, err := userNameFromResource(existingUser)
			if err != nil {
				return err
			}
			if existingUserName != updatedAttrs.POSIXName {
				return fmt.Errorf("%w: user '%s' already exists", spec.ErrUniqueness, updatedAttrs.POSIXName)
			}
		}
	}

	if updatedAttrs.HomeDirectory != currentAttrs.HomeDirectory {
		// check if the new home directory can be used
		err := f.checkForHomeDirectoryUniqueness(updatedAttrs.POSIXName, updatedAttrs.HomeDirectory)
		if err != nil {
			return err
		}
	}

	// Support password updates.
	nav := resource.Navigator()
	var password string
	if nav.Dot("password").HasError() {
		return nav.Error()
	}
	if nav.Current().IsUnassigned() {
		return nil
	}
	raw, _ := nav.Current().Raw().(string)
	hash, err := GenerateSHA512CryptFromPassword([]byte(raw))
	if err != nil {
		return err
	}
	password = hash
	nav.Retract()
	if nav.Dot(store.UserExtURI).HasError() {
		return nav.Error()
	}
	if nav.Dot("shadowPassword").HasError() {
		return nav.Error()
	}
	if nav.Replace(password).HasError() {
		return nav.Error()
	}
	return nil
}

func (f *workbenchFilter) checkForHomeDirectoryUniqueness(posixName string, homeDirectory string) error {
	filter := fmt.Sprintf("%s:posixUserName ne \"%s\" and %s:homeDirectory eq \"%s\"", store.UserExtURI, posixName, store.UserExtURI, homeDirectory)
	count, err := f.db.Count(context.Background(), filter)
	if err != nil {
		return fmt.Errorf("%w: error checking for existing home directory: %v", spec.ErrInternal, err)
	}
	if count > 0 {
		return fmt.Errorf("%w: homeDirectory '%s' is already taken", spec.ErrUniqueness, homeDirectory)
	}
	return nil
}

func (f *workbenchFilter) uidForUser(username string, id int, ctx context.Context) (int, error) {
	uidMu.Lock()
	defer uidMu.Unlock()
	var u *user.User
	if id != 0 {
		u, _ = user.LookupId(strconv.Itoa(id))
	}
	if u != nil && u.Username == username {
		// Everything matches.
		return id, nil
	}
	if u != nil {
		return id, fmt.Errorf("%w: user ID %d is already taken by '%s'",
			spec.ErrUniqueness, id, u.Username)
	}
	u, _ = user.Lookup(username)
	if u != nil && id != 0 && u.Uid != strconv.Itoa(id) {
		return id, fmt.Errorf("%w: user '%s' has ID %s, not %d",
			spec.ErrConflict, u.Username, u.Uid, id)
	}
	if u != nil {
		return strconv.Atoi(u.Uid)
	}
	// Find the next available UID by brute force. Yes, this is how adduser
	// works. We also need to check group to ensure that the primary GID is
	// available.
	id = f.nextUserId
	for {
		if id > maxUserId {
			return id, fmt.Errorf("%w: no user IDs remaining, max is %d",
				spec.ErrUniqueness, maxUserId)
		}
		u, _ = user.LookupId(strconv.Itoa(id))
		g, _ := user.LookupGroupId(strconv.Itoa(id))
		if u == nil && g == nil {
			useUid := func(id int) (int, error) {
				f.nextUserId = id + 1
				return id, nil
			}
			// first let's check the database to see if this uid is already taken,
			// in case the pwb nss module is not configured
			database := getRawDb(f.db)
			if database != nil {
				err := database.QueryRowContext(ctx, "SELECT user_id FROM licensed_users WHERE user_id = $1", id).Scan(&id)
				if err != nil {
					if err == sql.ErrNoRows {
						return useUid(id)
					}
				}
			} else {
				return useUid(id)
			}
		}
		id++
	}
}

func resourceFromQueryResult(q []*prop.Resource) (*prop.Resource, error) {
	if len(q) == 0 {
		return nil, nil
	}
	if len(q) > 1 {
		return nil, fmt.Errorf("%w: multiple users found", spec.ErrInternal)
	}
	return q[0], nil
}

func userNameFromResource(r *prop.Resource) (string, error) {
	nav := r.Navigator()
	if nav.Dot("userName").HasError() {
		return "", nav.Error()
	}
	result, ok := nav.Current().Raw().(string)
	if !ok {
		return "", fmt.Errorf("%w: userName is not a string", spec.ErrInternal)
	}
	return result, nil
}

func extractAttributes(r *prop.Resource) (workbenchAttributes, error) {
	nav := r.Navigator()
	var result workbenchAttributes
	if nav.Dot(store.UserExtURI).HasError() {
		return result, nav.Error()
	}
	if nav.Dot("posixUserId").HasError() {
		return result, nav.Error()
	}
	userId, ok := nav.Current().Raw().(int64)
	if !ok {
		return result, fmt.Errorf("%w: posixUserId is not an int64", spec.ErrInternal)
	}
	result.UserId = userId
	nav.Retract()
	if nav.Dot("posixUserName").HasError() {
		return result, nav.Error()
	}
	posixName, ok := nav.Current().Raw().(string)
	if !ok {
		return result, fmt.Errorf("%w: posixUserName is not a string", spec.ErrInternal)
	}
	result.POSIXName = posixName
	nav.Retract()
	if nav.Dot("homeDirectory").HasError() {
		return result, nav.Error()
	}
	homeDir, ok := nav.Current().Raw().(string)
	if !ok {
		return result, fmt.Errorf("%w: homeDirectory is not a string", spec.ErrInternal)
	}
	result.HomeDirectory = homeDir
	return result, nil
}
