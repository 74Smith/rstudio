/*
 * group_filters.go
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
	"unicode"

	"github.com/imulab/go-scim/pkg/v2/prop"
	"github.com/imulab/go-scim/pkg/v2/service/filter"
	"github.com/imulab/go-scim/pkg/v2/spec"
	store "github.com/rstudio/rstudio-pro/src/go/user_service/store"
)

const (
	defaultMinGroupId = 1000
	maxGroupId        = math.MaxInt32
)

var (
	gidMu sync.Mutex
)

type groupAttributes struct {
	GroupId     *int64
	POSIXName   string
	DisplayName string
}

// GroupFilter assigns and updates attributes from the Workbench group
// extension. It generates valid POSIX group names and IDs (if required) and
// enforces their uniqueness on the local system.
func GroupFilter(storeManager *store.StoreManager) filter.ByResource {
	// The minimum GID to use for new groups. This is configurable so that
	// we can avoid conflicts with existing groups on the system. The default
	// is 1000, which is the default for Linux.
	minGroupId, err := strconv.Atoi(os.Getenv("WORKBENCH_MIN_GROUP_ID"))
	if err != nil {
		minGroupId = defaultMinGroupId
	}
	slog.Info("Using a minimum gid", "value", minGroupId)
	// find the highest gid in the database
	nextId := minGroupId
	max := func(a, b int) int {
		if a > b {
			return a
		}
		return b
	}

	database := getRawDb(storeManager.GroupStore)
	if database != nil {
		var maxDbId int
		err := database.QueryRow("SELECT MAX(gid) FROM groups").Scan(&maxDbId)
		if err == nil {
			nextId = max(minGroupId, maxDbId+1)
		}
	}
	return &groupFilter{nextId, storeManager.GroupStore, storeManager.UserStore}
}

type groupFilter struct {
	nextGroupId int
	groupStore  *store.GroupStore
	userStore   *store.UserStore
}

func (f *groupFilter) Filter(ctx context.Context, resource *prop.Resource) error {
	// Use helper function to validate and get posix attributes
	posixName, groupId, err := f.validateAndDefaultPosixAttributes(ctx, resource)
	if err != nil {
		return err
	}

	// Update the resource with the validated/defaulted values
	nav := resource.Navigator()
	if nav.Dot(store.GroupExtURI).HasError() {
		return nav.Error()
	}
	if nav.Dot("posixGroupId").HasError() {
		return nav.Error()
	}
	if nav.Replace(groupId).HasError() {
		return nav.Error()
	}
	nav.Retract()
	if nav.Dot("posixGroupName").HasError() {
		return nav.Error()
	}
	if nav.Replace(posixName).HasError() {
		return nav.Error()
	}

	return nil
}

func (f *groupFilter) FilterRef(_ context.Context, resource *prop.Resource, current *prop.Resource) error {
	// FilterRef is called when updating a resource, where current is the existing resource and resource is the new resource.
	currentAttrs, err := extractGroupAttributes(current, nil)
	if err != nil {
		return err
	}
	updatedAttrs, err := extractGroupAttributes(resource, &currentAttrs)
	if err != nil {
		return err
	}

	// Helper to determine if GroupIds are different
	groupIdsAreDifferent := false
	if (updatedAttrs.GroupId == nil && currentAttrs.GroupId != nil) ||
		(updatedAttrs.GroupId != nil && currentAttrs.GroupId == nil) {
		groupIdsAreDifferent = true
	} else if updatedAttrs.GroupId != nil && currentAttrs.GroupId != nil {
		groupIdsAreDifferent = *updatedAttrs.GroupId != *currentAttrs.GroupId
	}

	if groupIdsAreDifferent && updatedAttrs.GroupId != nil {
		// check if the new group id can be used. db.go will enforce the uniqueness of the group id in the database
		g, _ := user.LookupGroupId(strconv.Itoa(int(*updatedAttrs.GroupId)))
		if g != nil && g.Name != updatedAttrs.POSIXName {
			return fmt.Errorf("%w: group ID %d is already taken by '%s'", spec.ErrUniqueness, *updatedAttrs.GroupId, g.Name)
		}
	}

	if updatedAttrs.POSIXName != currentAttrs.POSIXName {
		// check if the new group name can be used
		g, _ := user.LookupGroup(updatedAttrs.POSIXName)

		if g != nil {
			existingGid, err := strconv.Atoi(g.Gid)
			if err != nil {
				return fmt.Errorf("%w: error checking for existing group: %v", spec.ErrInternal, err)
			}
			if updatedAttrs.GroupId == nil || existingGid != int(*updatedAttrs.GroupId) {
				return fmt.Errorf("%w: group '%s' already exists with groupId %d", spec.ErrUniqueness, updatedAttrs.POSIXName, existingGid)
			}
		}

		// Use helper function to validate the new posix group name
		updateDisplayName, err := displayNameFromResource(resource)
		if err != nil {
			return err
		}
		if err := f.validatePosixGroupName(context.Background(), updatedAttrs.POSIXName, updateDisplayName); err != nil {
			return err
		}
	}

	return nil
}

func (f *groupFilter) gidForGroup(groupname string, id int, ctx context.Context) (int, error) {
	gidMu.Lock()
	defer gidMu.Unlock()
	var g *user.Group
	if id != 0 {
		g, _ = user.LookupGroupId(strconv.Itoa(id))
	}
	if g != nil && g.Name == groupname {
		// Everything matches.
		return id, nil
	}
	if g != nil {
		return id, fmt.Errorf("%w: group ID %d is already taken by '%s'",
			spec.ErrUniqueness, id, g.Name)
	}
	g, _ = user.LookupGroup(groupname)
	if g != nil && id != 0 && g.Gid != strconv.Itoa(id) {
		return id, fmt.Errorf("%w: group '%s' already exists with GID %s, not %d",
			spec.ErrConflict, g.Name, g.Gid, id)
	}
	if g != nil {
		return strconv.Atoi(g.Gid)
	}

	// If we've been provided an id, we should use that, but first check if it's taken in the database
	if id != 0 {
		// Check the database to see if this gid is already taken by a different group
		if err := checkGroupIdTakenByOtherGroup(ctx, f.groupStore, id, groupname); err != nil {
			return id, err
		}

		// Check the database to see if this gid conflicts with an existing user's uid
		if err := checkGroupIdConflictsWithUser(ctx, f.userStore, id); err != nil {
			return id, err
		}

		slog.Debug("Using provided group ID", "id", id)
		return id, nil
	}

	// Find the next available GID by brute force. Yes, this is how addgroup
	// works. We also need to check user to ensure that the primary UID is
	// not already taken.
	id = f.nextGroupId
	for {
		if id > maxGroupId {
			return id, fmt.Errorf("%w: no group IDs remaining, max is %d",
				spec.ErrUniqueness, maxGroupId)
		}
		g, _ = user.LookupGroupId(strconv.Itoa(id))
		u, _ := user.LookupId(strconv.Itoa(id))
		if g == nil && u == nil {
			useGid := func(id int) (int, error) {
				f.nextGroupId = id + 1
				return id, nil
			}
			// first let's check the database to see if this gid is already taken by a different group,
			// in case the pwb nss module is not configured
			if err := checkGroupIdTakenByOtherGroup(ctx, f.groupStore, id, groupname); err == nil {
				// Check if this gid conflicts with an existing user's uid
				if err := checkGroupIdConflictsWithUser(ctx, f.userStore, id); err == nil {
					// if the gid is not taken by groups or users, we can use it
					return useGid(id)
				}
			}
		}
		id++
	}
}

func displayNameFromResource(r *prop.Resource) (string, error) {
	nav := r.Navigator()
	if nav.Dot("displayName").HasError() {
		return "", fmt.Errorf("%w: missing required field 'displayName'", spec.ErrInvalidValue)
	}
	result, ok := nav.Current().Raw().(string)
	if !ok {
		return "", fmt.Errorf("%w: displayName is not a string", spec.ErrInvalidValue)
	}
	return result, nil
}

// ref will be used to replace any attributes that are missing
func extractGroupAttributes(r *prop.Resource, ref *groupAttributes) (groupAttributes, error) {
	nav := r.Navigator()
	var result groupAttributes

	if nav.Dot("displayName").HasError() {
		return result, fmt.Errorf("%w: missing required field 'displayName'", spec.ErrInvalidValue)
	}

	// Check if display name is empty or not a string
	rawDisplayName := nav.Current().Raw()
	if rawDisplayName == nil || nav.Current().IsUnassigned() {
		return result, fmt.Errorf("%w: missing required field 'displayName'", spec.ErrInvalidValue)
	}

	displayName, ok := rawDisplayName.(string)
	if !ok || displayName == "" {
		return result, fmt.Errorf("%w: missing required field 'displayName'", spec.ErrInvalidValue)
	}
	result.DisplayName = displayName
	nav.Retract()

	if nav.Dot(store.GroupExtURI).HasError() {
		// We don't need to validate schema here since the ValidationFilter already does that
		// Just pass through the error from the Navigator
		return result, nav.Error()
	}
	if nav.Dot("posixGroupId").HasError() {
		if strings.Contains(nav.Error().Error(), "not found") {
			// This is fine if we have a reference to use
			if ref != nil {
				result.GroupId = ref.GroupId
				nav.Retract()
			} else {
				// Signal that a new group ID should be assigned later
				// This will be handled by gidForGroup which assigns IDs based on minGroupId
				result.GroupId = nil
				nav.Retract()
			}
		} else {
			return result, fmt.Errorf("%w: invalid posixGroupId", spec.ErrInvalidValue)
		}
	} else {
		if nav.Current().IsUnassigned() && ref != nil {
			if ref.GroupId != nil {
				if nav.Replace(*ref.GroupId).HasError() {
					return result, fmt.Errorf("%w: failed to assign reference GroupId", spec.ErrInvalidValue)
				}
			}
		}
		groupId, ok := nav.Current().Raw().(int64)
		if !ok {
			return result, fmt.Errorf("%w: posixGroupId is not an int64", spec.ErrInvalidValue)
		}
		// Create a copy of the value to store as pointer
		value := groupId
		result.GroupId = &value
		nav.Retract()
	}

	if nav.Dot("posixGroupName").HasError() {
		if strings.Contains(nav.Error().Error(), "not found") {
			if ref != nil {
				result.POSIXName = ref.POSIXName
				nav.Retract()
			} else {
				// We'll derive it from displayName
				result.POSIXName = coerceToPosixName(result.DisplayName)
				nav.Retract()
			}
		} else {
			return result, fmt.Errorf("%w: invalid posixGroupName", spec.ErrInvalidValue)
		}
	} else {
		if nav.Current().IsUnassigned() && ref != nil {
			if nav.Replace(ref.POSIXName).HasError() {
				return result, fmt.Errorf("%w: failed to assign reference POSIXName", spec.ErrInvalidValue)
			}
		}
		posixName, ok := nav.Current().Raw().(string)
		if !ok {
			return result, fmt.Errorf("%w: posixGroupName is not a string", spec.ErrInvalidValue)
		}
		result.POSIXName = posixName
	}

	return result, nil
}

// coerceToPosixName converts a display name to a valid POSIX group name
// POSIX group names should:
// - Start with a letter or underscore
// - Contain only letters, digits, underscores, and hyphens
// - Be lowercase
// - Not exceed 32 characters (though this is system-dependent)
func coerceToPosixName(displayName string) string {
	originalName := displayName

	if displayName == "" {
		slog.Info("Auto-generating POSIX group name", "original", originalName, "generated", "group", "reason", "empty display name")
		return "group"
	}

	// Convert to lowercase
	name := strings.ToLower(displayName)

	// Replace spaces with underscores
	name = strings.ReplaceAll(name, " ", "_")

	// Keep only valid characters (letters, digits, underscores, hyphens)
	var result strings.Builder
	invalidCharsFound := false
	for _, r := range name {
		if unicode.IsLetter(r) || unicode.IsDigit(r) || r == '_' || r == '-' {
			result.WriteRune(r)
		} else {
			// Replace invalid chars with underscore
			result.WriteRune('_')
			invalidCharsFound = true
		}
	}

	finalName := result.String()

	// Remove consecutive underscores
	originalLength := len(finalName)
	for strings.Contains(finalName, "__") {
		finalName = strings.ReplaceAll(finalName, "__", "_")
	}
	consecutiveUnderscoresRemoved := originalLength != len(finalName)

	// If empty, starts with a digit, or doesn't start with letter/underscore, prepend "group_"
	prefixAdded := false
	if finalName == "" || unicode.IsDigit(rune(finalName[0])) ||
		(!unicode.IsLetter(rune(finalName[0])) && finalName[0] != '_') {
		finalName = "group_" + finalName
		prefixAdded = true
	}

	// Limit length to 32 characters
	truncated := false
	if len(finalName) > 32 {
		finalName = finalName[:32]
		truncated = true
	}

	// Log the transformation if any changes were made
	if originalName != finalName {
		transformations := []string{}
		if originalName != strings.ToLower(originalName) {
			transformations = append(transformations, "converted to lowercase")
		}
		if strings.Contains(originalName, " ") {
			transformations = append(transformations, "replaced spaces with underscores")
		}
		if invalidCharsFound {
			transformations = append(transformations, "replaced invalid characters with underscores")
		}
		if consecutiveUnderscoresRemoved {
			transformations = append(transformations, "removed consecutive underscores")
		}
		if prefixAdded {
			transformations = append(transformations, "added 'group_' prefix")
		}
		if truncated {
			transformations = append(transformations, "truncated to 32 characters")
		}

		slog.Info("Auto-generated POSIX group name",
			"original", originalName,
			"generated", finalName,
			"transformations", strings.Join(transformations, ", "))
	}

	return finalName
}

// validatePosixGroupName checks if a posix group name is unique and doesn't conflict with users
func (f *groupFilter) validatePosixGroupName(ctx context.Context, posixName, displayName string) error {
	// Check if there's an existing group with the same posix name
	filter := fmt.Sprintf(store.GroupExtURI+":posixGroupName eq \"%s\"", posixName)
	queryResult, err := f.groupStore.Query(ctx, filter, nil, nil, nil)
	if err != nil {
		return fmt.Errorf("%w: error checking for existing group: %v", spec.ErrInternal, err)
	}
	existingGroup, err := resourceFromQueryResult(queryResult)
	if err != nil {
		return err
	}
	if existingGroup != nil {
		existingDisplayName, err := displayNameFromResource(existingGroup)
		if err != nil {
			return err
		}
		if existingDisplayName != displayName {
			return fmt.Errorf("%w: posixGroupName '%s' is already taken", spec.ErrUniqueness, posixName)
		}
	}

	// Check that the posix group name doesn't collide with a user's posix name
	userFilter := fmt.Sprintf(store.UserExtURI+":posixUserName eq \"%s\"", posixName)
	userQueryResult, err := f.userStore.Query(ctx, userFilter, nil, nil, nil)
	if err != nil {
		return fmt.Errorf("%w: error checking for existing user: %v", spec.ErrInternal, err)
	}
	existingUser, err := resourceFromQueryResult(userQueryResult)
	if err != nil {
		return err
	}
	if existingUser != nil {
		return fmt.Errorf("%w: posixGroupName '%s' conflicts with existing user", spec.ErrUniqueness, posixName)
	}

	return nil
}

// validateAndDefaultPosixAttributes extracts posix attributes from resource, applies defaults, and validates uniqueness
func (f *groupFilter) validateAndDefaultPosixAttributes(ctx context.Context, resource *prop.Resource) (string, int, error) {
	var displayName string
	var id int
	nav := resource.Navigator()

	// Grab the displayName for later use
	if nav.Dot("displayName").HasError() {
		// Return a client error (400 Bad Request) instead of an internal server error
		return "", 0, fmt.Errorf("%w: missing required field 'displayName'", spec.ErrInvalidValue)
	}

	// Check if display name is empty or not a string
	rawDisplayName := nav.Current().Raw()
	if rawDisplayName == nil || nav.Current().IsUnassigned() {
		return "", 0, fmt.Errorf("%w: missing required field 'displayName'", spec.ErrInvalidValue)
	}

	var ok bool
	displayName, ok = rawDisplayName.(string)
	if !ok || displayName == "" {
		return "", 0, fmt.Errorf("%w: missing required field 'displayName'", spec.ErrInvalidValue)
	}

	nav.Retract()

	if nav.Dot(store.GroupExtURI).HasError() {
		// We don't need to validate schema here since the ValidationFilter already does that
		// Just pass through the error from the Navigator
		return "", 0, nav.Error()
	}

	// Handle posixGroupId
	if nav.Dot("posixGroupId").HasError() {
		if strings.Contains(nav.Error().Error(), "not found") {
			// This is fine, we'll assign a default value later
			nav.Retract()
			nav.Dot(store.GroupExtURI) // Return to the extension namespace
		} else {
			return "", 0, fmt.Errorf("%w: invalid posixGroupId", spec.ErrInvalidValue)
		}
	}
	if !nav.Current().IsUnassigned() {
		id = int(nav.Current().Raw().(int64))
	}
	nav.Retract()

	// Handle posixGroupName
	if nav.Dot("posixGroupName").HasError() {
		if strings.Contains(nav.Error().Error(), "not found") {
			// This is fine, we'll derive it from displayName
			nav.Retract()
			nav.Dot(store.GroupExtURI) // Return to the extension namespace
		} else {
			return "", 0, fmt.Errorf("%w: invalid posixGroupName", spec.ErrInvalidValue)
		}
	}
	var posixName string
	if !nav.Current().IsUnassigned() {
		posixName = nav.Current().Raw().(string)
	} else {
		// If none is provided, create a POSIX group name by coercing the
		// displayName into a valid POSIX group name
		posixName = coerceToPosixName(displayName)
	}
	nav.Retract()

	// Validate posix group name uniqueness
	if err := f.validatePosixGroupName(ctx, posixName, displayName); err != nil {
		return "", 0, err
	}

	// Get or assign group ID
	groupId, err := f.gidForGroup(posixName, id, ctx)
	if err != nil {
		return "", 0, err
	}

	return posixName, groupId, nil
}

// checkGroupIdConflictsWithUser checks if a group ID conflicts with any existing user ID
func checkGroupIdConflictsWithUser(ctx context.Context, userStore *store.UserStore, groupId int) error {
	filter := fmt.Sprintf("%s:posixUserId eq %d", store.UserExtURI, groupId)
	count, err := userStore.Count(ctx, filter)
	if err != nil {
		return fmt.Errorf("%w: error checking for existing user: %v", spec.ErrInternal, err)
	}
	if count > 0 {
		return fmt.Errorf("%w: group ID %d conflicts with existing user ID", spec.ErrUniqueness, groupId)
	}
	return nil
}

// checkGroupIdTakenByOtherGroup checks if a group ID is taken by another group (excluding specific group name)
func checkGroupIdTakenByOtherGroup(ctx context.Context, groupStore *store.GroupStore, groupId int, excludeGroupName string) error {
	filter := fmt.Sprintf("%s:posixGroupId eq %d and %s:posixGroupName ne \"%s\"", store.GroupExtURI, groupId, store.GroupExtURI, excludeGroupName)
	count, err := groupStore.Count(ctx, filter)
	if err != nil {
		return fmt.Errorf("%w: error checking for existing group: %v", spec.ErrInternal, err)
	}
	if count > 0 {
		return fmt.Errorf("%w: group ID %d is already taken by another group", spec.ErrUniqueness, groupId)
	}
	return nil
}
