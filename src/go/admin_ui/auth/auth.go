package auth

import (
	"errors"
	"os/user"

	"github.com/msteinert/pam/v2"
)

// I think we should be opinionated about this and require that these groups
// are the only valid groups for users with access to this service
//
// Groups and roles within the admin service should not be linked to the
// operating system, and I want to avoid interacting with the operating system
// as much as possible to avoid trouble
//
// This is specifically to avoid confusing support issues and
// misconfigurations, and also to just avoid allowing this service to be
// configured at all
var validGroupNames = map[string]string{
	"rstudio-admins":   "",
	"workbench-admins": "",
}
var validGids = map[string]string{}

func init() {
	for name, _ := range validGroupNames {
		group, err := user.LookupGroup(name)
		if err != nil {
			continue
		}
		validGroupNames[name] = group.Gid
		validGids[group.Gid] = name
	}
}

func CheckUserGroups(username string) (string, error) {
	user, err := user.Lookup(username)
	if err != nil {
		return "", errors.New("user not found")
	}

	groups, err := user.GroupIds()
	if err != nil {
		return "", errors.New("error getting groups")
	}

	for _, gid := range groups {
		group, ok := validGids[gid]
		if ok {
			return group, nil
		}
	}

	return "", errors.New("user not in valid group")
}

func AuthPam(username string, password string) bool {
	// lifted from the documentation
	t, err := pam.StartFunc("passwd", "", func(s pam.Style, msg string) (string, error) {
		switch s {
		case pam.PromptEchoOff:
			return password, nil
		case pam.PromptEchoOn:
			return username, nil
		case pam.ErrorMsg:
			return "", nil
		case pam.TextInfo:
			return "", nil
		default:
			return "", errors.New("unrecognized message style")
		}
	})

	if err != nil {
		return false
	}

	defer func() {
		_ = t.End()
	}()
	err = t.Authenticate(0)
	if err != nil {
		return false
	}

	return true
}
