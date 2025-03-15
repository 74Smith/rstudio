package store

import (
	"fmt"
	"io/fs"
	"os"
	"path/filepath"
	"strings"
	"syscall"
)

// CreateHomeDirectory creates a home directory for the user if it does not
// already exist, copying in the contents of /etc/skel in the process. It is
// essentially a clone of the mkhomedir_helper binary from Linux PAM.
//
// Modifying the contents of /home normally requires elevated privileges.
func CreateHomeDirectory(dir string, uid int, gid int) error {
	return CreateHomeDirectoryFromSkeleton(dir, uid, gid, "/etc/skel")
}

// CreateHomeDirectoryFromSkeleton is like CreateHomeDirectory but allows
// passing the "skeleton" directory, largely for testing purposes.
func CreateHomeDirectoryFromSkeleton(
	dir string,
	uid int,
	gid int,
	skelDir string,
) error {
	if !strings.HasPrefix(dir, "/") {
		return fmt.Errorf("home directory path %q must be absolute", dir)
	}
	// Confirm that existing directories have correct ownership.
	info, err := os.Stat(dir)
	if err != nil && !os.IsNotExist(err) {
		return err
	}
	if err == nil {
		stat := info.Sys().(*syscall.Stat_t)
		if int(stat.Uid) == uid && int(stat.Gid) == gid {
			return nil
		}
		return fmt.Errorf(
			"home directory path %q seems to be owned by an existing user",
			dir)
	}
	parent := filepath.Dir(dir)
	if _, err := os.Stat(parent); err != nil {
		// We could in theory create parent directories, but the permission
		// story would be complicated.
		return fmt.Errorf("home directory parent %q must exist: %w", parent,
			err)
	}
	// Unlike mkhomedir_helper, directory permissions are not configurable.
	if err := os.Mkdir(dir, 0700); err != nil {
		return fmt.Errorf("failed to create home directory %q: %w", dir, err)
	}
	// Copy everything out of the skeleton directory.
	err = filepath.Walk(skelDir, func(src string, info fs.FileInfo, err error) error {
		if err != nil || src == skelDir {
			return err
		}
		relPath, _ := filepath.Rel(skelDir, src)
		dst := filepath.Join(dir, relPath)
		// Special handling for symlinks.
		if info.Mode()&os.ModeSymlink != 0 {
			target, err := os.Readlink(src)
			if err != nil {
				// Like mkhomedir_helper, skip links we can't read.
				return nil
			}
			if err = os.Symlink(target, dst); err != nil {
				// We should never fail to create a symlink in a directory we
				// just created.
				return fmt.Errorf("failed to create symlink at %s: %w", dst,
					err)
			}
			// Note: make sure we lchown(2) so that we operate on the
			// destination, not the target (which is probably owned by root).
			return os.Lchown(dst, uid, gid)
		}
		if info.IsDir() {
			if err = os.Mkdir(dst, info.Mode()); err != nil {
				// Again, this should never happen.
				return err
			}
			return os.Chown(dst, uid, gid)
		}
		r, err := os.Open(src)
		if err != nil {
			return err
		}
		defer r.Close()
		w, err := os.OpenFile(dst, os.O_WRONLY|os.O_CREATE|os.O_TRUNC,
			info.Mode())
		if err != nil {
			return err
		}
		defer w.Close()
		if _, err := w.ReadFrom(r); err != nil {
			return fmt.Errorf("failed to copy file contents from %s to %s: %w",
				src, dst, err)
		}
		return os.Chown(dst, uid, gid)
	})
	if err != nil {
		return fmt.Errorf(
			"failed to copy the contents of %s to home directory: %w",
			skelDir, err)
	}
	if err := os.Chown(dir, uid, gid); err != nil {
		return fmt.Errorf("failed to change home directory ownership: %w", err)
	}
	return nil
}

// RenameHomeDirectory does what you'd expect. Note that modifying the contents
// of /home normally requires elevated privileges.
func RenameHomeDirectory(oldpath string, newpath string) error {
	if !strings.HasPrefix(newpath, "/") {
		return fmt.Errorf("home directory path %q must be absolute",
			newpath)
	}
	if err := os.Rename(oldpath, newpath); err != nil {
		return fmt.Errorf("failed to rename home directory %q to %q: %w",
			oldpath, newpath, err)
	}
	return nil
}
