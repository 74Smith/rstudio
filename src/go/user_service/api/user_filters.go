/*
 * user_filters.go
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
	"fmt"
	"log/slog"
	"math"
	"os"
	"os/user"
	"strconv"
	"strings"
	"sync"
	"time"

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

type userAttributes struct {
	Active        bool
	UserId        int64
	POSIXName     string
	HomeDirectory string
	Locked        bool
}

// UserFilter assigns and updates attributes from the Workbench user
// extension. It generates valid POSIX usernames and IDs (if required) and
// enforces their uniqueness on the local system.
func UserFilter(storeManager *store.StoreManager) filter.ByResource {
	// The minimum UID to use for new users. This is configurable so that
	// we can avoid conflicts with existing users on the system. The default
	// is 1000, which is the default for Linux.
	minUserId, err := strconv.Atoi(os.Getenv("WORKBENCH_MIN_USER_ID"))
	if err != nil || minUserId < 0 {
		minUserId = defaultMinUserId
	}
	slog.Info("Using a minimum uid", "value", minUserId)
	// find the highest uid in the database
	nextId := minUserId
	max := func(a, b int) int {
		if a > b {
			return a
		}
		return b
	}
	database := getRawDb(storeManager.UserStore)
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
	return &userFilter{nextId, limit, storeManager.UserStore, storeManager.GroupStore}
}

type userFilter struct {
	nextUserId      int
	activeUserLimit int
	userStore       *store.UserStore
	groupStore      *store.GroupStore
}

func (f *userFilter) Filter(ctx context.Context, resource *prop.Resource) error {
	var username string
	var id int
	var password string
	nav := resource.Navigator()
	if nav.Dot("active").HasError() {
		return nav.Error()
	}
	if nav.Current().IsUnassigned() {
		nav.Replace(false)
	}
	active, _ := nav.Current().Raw().(bool)
	nav.Retract()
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
	queryResult, err := f.userStore.Query(ctx, filter, nil, nil, nil)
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

	// Check that the posix user name doesn't collide with a group's posix name
	groupFilter := fmt.Sprintf(store.GroupExtURI+":posixGroupName eq \"%s\"", posixName)
	groupQueryResult, err := f.groupStore.Query(ctx, groupFilter, nil, nil, nil)
	if err != nil {
		return fmt.Errorf("%w: error checking for existing group: %v", spec.ErrInternal, err)
	}
	existingGroup, err := resourceFromQueryResult(groupQueryResult)
	if err != nil {
		return err
	}
	if existingGroup != nil {
		return fmt.Errorf("%w: posixUserName '%s' conflicts with existing group", spec.ErrUniqueness, posixName)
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

	if nav.Dot("locked").HasError() {
		return nav.Error()
	}
	if nav.Replace(!active).HasError() {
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
		if nav.Replace(defaultHomeDirectory(posixName)).HasError() {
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

func (f *userFilter) FilterRef(_ context.Context, resource *prop.Resource, current *prop.Resource) error {
	// FilterRef is called when updating a resource, where current is the existing resource and resource is the new resource.
	currentAttrs, err := extractAttributes(current, nil)
	if err != nil {
		return err
	}
	updatedAttrs, err := extractAttributes(resource, &currentAttrs)
	if err != nil {
		return err
	}

	if updatedAttrs.UserId != currentAttrs.UserId {
		// check if the new user id can be used. db.go will enforce the uniqueness of the user id in the database
		u, _ := user.LookupId(strconv.Itoa(int(updatedAttrs.UserId)))
		if u != nil && u.Username != updatedAttrs.POSIXName {
			return fmt.Errorf("%w: user ID %d is already taken by '%s'", spec.ErrUniqueness, updatedAttrs.UserId, u.Username)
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
		q, err := f.userStore.Query(context.Background(), filter, nil, nil, nil)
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
			updateUserName, err := userNameFromResource(resource)
			if err != nil {
				return err
			}
			if existingUserName != updateUserName {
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

	// If the user is being activated and they are currently locked, check if we are able to unlock the user
	if updatedAttrs.Active && currentAttrs.Locked {
		err := f.checkUnlockUser(resource)
		if err != nil {
			return err
		}
	}

	nav := resource.Navigator()

	// If the user is being deactivated, lock the user
	if !updatedAttrs.Active {
		if nav.Dot(store.UserExtURI).HasError() {
			return nav.Error()
		}
		if nav.Dot("locked").HasError() {
			return nav.Error()
		}
		if nav.Replace(true).HasError() {
			return nav.Error()
		}
		nav.Retract()
		nav.Retract()
	}

	// Support password updates.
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

func (f *userFilter) checkForHomeDirectoryUniqueness(posixName string, homeDirectory string) error {
	filter := fmt.Sprintf("%s:posixUserName ne \"%s\" and %s:homeDirectory eq \"%s\"", store.UserExtURI, posixName, store.UserExtURI, homeDirectory)
	count, err := f.userStore.Count(context.Background(), filter)
	if err != nil {
		return fmt.Errorf("%w: error checking for existing home directory: %v", spec.ErrInternal, err)
	}
	if count > 0 {
		return fmt.Errorf("%w: homeDirectory '%s' is already taken", spec.ErrUniqueness, homeDirectory)
	}
	return nil
}

func (f *userFilter) checkUnlockUser(user *prop.Resource) error {
	// In this context, we already know the user is currently locked and we are trying to unlock it.
	// We need to check if the user's last sign in is within the last year to see if they would be considered an active user
	nav := user.Navigator()
	if nav.Dot(store.UserExtURI).HasError() {
		return nav.Error()
	}
	if nav.Dot("lastSignIn").HasError() {
		return nav.Error()
	}
	lastSignIn := ""
	if !nav.Current().IsUnassigned() {
		lastSignIn = nav.Current().Raw().(string)
	}
	nav.Retract()
	var lockTheUser bool
	active, err := f.isUserActive(lastSignIn)
	if err != nil {
		return err
	}
	if active {
		// The user would be considered an active user, so we need to check if the active user limit has been reached
		limitReached, err := f.isUserLimitReached()
		if err != nil {
			return err
		}
		if limitReached {
			lockTheUser = true
		} else {
			lockTheUser = false
		}

	} else {
		// We are OK to unlock the user since they won't count towards the license limit until they try and log in
		// Set the user locked attribute to false
		lockTheUser = false
	}

	if nav.Dot("locked").HasError() {
		return nav.Error()
	}
	if nav.Replace(lockTheUser).HasError() {
		return nav.Error()
	}
	return nil
}

func (f *userFilter) isUserActive(lastSignIn string) (bool, error) {
	if lastSignIn == "" {
		return false, nil
	}
	// A user is considered active if they have signed in within the last year
	yearAgo := time.Now().UTC().AddDate(-1, 0, 0)
	lastSignInTime, err := time.Parse("2006-01-02T15:04:05.000000Z", lastSignIn)
	if err != nil {
		return false, fmt.Errorf("%w: error parsing lastSignIn: %v", spec.ErrInternal, err)
	}
	return lastSignInTime.After(yearAgo), nil
}

func (f *userFilter) isUserLimitReached() (bool, error) {
	// If the limit is set to 0, the license has no limit on named users
	if f.activeUserLimit == 0 {
		slog.Info("Named user limit is not set")
		return false, nil
	}
	var numActiveUsers int
	yearAgo := time.Now().UTC().AddDate(-1, 0, 0)
	yearAgoStr := yearAgo.Format("2006-01-02T15:04:05.000000Z")

	// The number of active users is the number of users that are not locked and have signed in within the last year
	filter := fmt.Sprintf("%s:locked eq false and %s:lastSignIn gt \"%s\"", store.UserExtURI, store.UserExtURI, yearAgoStr)
	numActiveUsers, err := f.userStore.Count(context.Background(), filter)
	if err != nil {
		return false, err
	}
	if numActiveUsers >= f.activeUserLimit {
		return true, nil
	}
	return false, nil
}

func (f *userFilter) uidForUser(username string, id int, ctx context.Context) (int, error) {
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
		return id, fmt.Errorf("%w: user '%s' already exists with ID %s, not %d",
			spec.ErrConflict, u.Username, u.Uid, id)
	}
	if u != nil {
		return strconv.Atoi(u.Uid)
	}

	// If we've been provided an id, we should use that, but first check if it's taken in the database
	if id != 0 {
		// Check the database to see if this uid is already taken by a different user
		if err := checkUserIdTakenByOtherUser(ctx, f.userStore, id, username); err != nil {
			return id, err
		}

		// Check the database to see if this uid conflicts with an existing group's gid
		if err := checkUserIdConflictsWithGroup(ctx, f.groupStore, id); err != nil {
			return id, err
		}

		slog.Debug("Using provided user ID", "id", id)
		return id, nil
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
			// first let's check the database to see if this uid is already taken by a different user,
			// in case the pwb nss module is not configured
			if err := checkUserIdTakenByOtherUser(ctx, f.userStore, id, username); err == nil {
				// Check if this uid conflicts with an existing group's gid
				if err := checkUserIdConflictsWithGroup(ctx, f.groupStore, id); err == nil {
					// if the uid is not taken by users or groups, we can use it
					return useUid(id)
				}
			}
		}
		id++
	}
}

// checkUserIdConflictsWithGroup checks if a user ID conflicts with any existing group ID
func checkUserIdConflictsWithGroup(ctx context.Context, groupStore *store.GroupStore, userId int) error {
	filter := fmt.Sprintf("%s:posixGroupId eq %d", store.GroupExtURI, userId)
	count, err := groupStore.Count(ctx, filter)
	if err != nil {
		return fmt.Errorf("%w: error checking for existing group: %v", spec.ErrInternal, err)
	}
	if count > 0 {
		return fmt.Errorf("%w: user ID %d conflicts with existing group ID", spec.ErrUniqueness, userId)
	}
	return nil
}

// checkUserIdTakenByOtherUser checks if a user ID is taken by another user (excluding specific username)
func checkUserIdTakenByOtherUser(ctx context.Context, userStore *store.UserStore, userId int, excludeUserName string) error {
	filter := fmt.Sprintf("%s:posixUserId eq %d and %s:posixUserName ne \"%s\"", store.UserExtURI, userId, store.UserExtURI, excludeUserName)
	count, err := userStore.Count(ctx, filter)
	if err != nil {
		return fmt.Errorf("%w: error checking for existing user: %v", spec.ErrInternal, err)
	}
	if count > 0 {
		return fmt.Errorf("%w: user ID %d is already taken by another user", spec.ErrUniqueness, userId)
	}
	return nil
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

// ref will be used to replace any attributes that are missing
func extractAttributes(r *prop.Resource, ref *userAttributes) (userAttributes, error) {
	nav := r.Navigator()
	var result userAttributes
	if nav.Dot("active").HasError() {
		return result, nav.Error()
	}
	active, ok := nav.Current().Raw().(bool)
	if !ok {
		return result, fmt.Errorf("%w: active is not a bool", spec.ErrInternal)
	}
	result.Active = active
	nav.Retract()
	if nav.Dot(store.UserExtURI).HasError() {
		return result, nav.Error()
	}
	if nav.Dot("posixUserId").HasError() {
		return result, nav.Error()
	}
	if nav.Current().IsUnassigned() && ref != nil {
		if nav.Replace(ref.UserId).HasError() {
			return result, nav.Error()
		}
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
	if nav.Current().IsUnassigned() && ref != nil {
		if nav.Replace(ref.POSIXName).HasError() {
			return result, nav.Error()
		}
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
	if nav.Current().IsUnassigned() {
		if ref != nil && ref.HomeDirectory != "" {
			if nav.Replace(ref.HomeDirectory).HasError() {
				return result, nav.Error()
			}
		} else {
			// in certain migration scenarios, the home directory may be uninitialized
			if nav.Replace(defaultHomeDirectory(posixName)).HasError() {
				return result, nav.Error()
			}
		}
	}
	homeDir, ok := nav.Current().Raw().(string)
	if !ok {
		return result, fmt.Errorf("%w: homeDirectory is not a string", spec.ErrInternal)
	}
	result.HomeDirectory = homeDir
	nav.Retract()
	if nav.Dot("locked").HasError() {
		return result, nav.Error()
	}
	if nav.Current().IsUnassigned() && ref != nil {
		if nav.Replace(ref.Locked).HasError() {
			return result, nav.Error()
		}
	}
	locked, ok := nav.Current().Raw().(bool)
	if !ok {
		return result, fmt.Errorf("%w: locked is not a bool", spec.ErrInternal)
	}
	result.Locked = locked
	return result, nil
}

func defaultHomeDirectory(posixName string) string {
	if homeDirRoot == "" {
		homeDirRoot = "/home"
	}
	return homeDirRoot + "/" + posixName
}
