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

	"fmt"
	"os"
	"os/user"
	"strconv"
	"strings"
	"sync"

	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/imulab/go-scim/pkg/v2/service/filter"
	"github.com/imulab/go-scim/pkg/v2/spec"
)

const userExtURI = "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"

const (
	minUserId = 1000
	maxUserId = 60000
)

var (
	homeDirRoot = os.Getenv("WORKBENCH_USER_SERVICE_HOME_DIR_ROOT")
	uidMu       sync.Mutex
)

// WorkbenchFilter assigns and updates attributes from the Workbench user
// extension. It generates valid POSIX usernames and IDs (if required) and
// enforces their uniqueness on the local system.
func WorkbenchFilter(db *sql.DB) filter.ByResource {
	// find the highest uid in the database
	nextId := minUserId
	max := func(a, b int) int {
		if a > b {
			return a
		}
		return b
	}
	if db != nil {
		var maxDbId int
		err := db.QueryRow("SELECT MAX(user_id) FROM licensed_users").Scan(&maxDbId)
		if err == nil {
			nextId = max(minUserId, maxDbId+1)
		}
	}
	return &workbenchFilter{nextId, db}
}

type workbenchFilter struct {
	nextUserId int
	database   *sql.DB
}

func (f *workbenchFilter) Filter(ctx context.Context, resource *prop.Resource) error {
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
	if nav.Dot(userExtURI).HasError() {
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
	if !nav.Current().IsUnassigned() {
		username = nav.Current().Raw().(string)
	} else {
		// If none is provided, create a POSIX username by dropping the
		// @domain part of the email. This is what we do in Colorado,
		// and seems like a sensible default. Customers that want to
		// control this themselves will need to map the attribute in
		// their identity provider.
		username = strings.Split(username, "@")[0]
	}
	nav.Retract()
	id, err := f.uidForUser(username, id, ctx)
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
	if nav.Replace(username).HasError() {
		return nav.Error()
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
	nav.Retract()
	// If a home directory was provided use that, otherwise generate one from the root
	// directory and username.
	if nav.Dot("homeDirectory").HasError() {
		return nav.Error()
	}
	if nav.Current().IsUnassigned() {
		if homeDirRoot == "" {
			homeDirRoot = "/home"
		}
		if nav.Replace(homeDirRoot + "/" + username).HasError() {
			return nav.Error()
		}
	}

	return nil
}

func (f *workbenchFilter) FilterRef(_ context.Context, resource *prop.Resource, current *prop.Resource) error {
	// Support password updates.
	var password string
	nav := resource.Navigator()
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
	if nav.Dot(userExtURI).HasError() {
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
			if f.database != nil {
				err := f.database.QueryRowContext(ctx, "SELECT user_id FROM licensed_users WHERE user_id = $1", id).Scan(&id)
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
