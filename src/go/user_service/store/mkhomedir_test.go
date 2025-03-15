package store

import (
	"os"
	"testing"
)

const nobodyUid = 65534

func TestExistingHomeDirectory(t *testing.T) {
	uid, gid := os.Getuid(), os.Getgid()
	if err := CreateHomeDirectory(t.TempDir(), uid, gid); err != nil {
		t.Errorf("expected no error, got : %v", err)
	}
}

func TestPreOwnedHomeDirectory(t *testing.T) {
	if err := CreateHomeDirectory(t.TempDir(), 0, 0); err == nil {
		t.Errorf("expected an error, got none")
	}
}

func TestBadHomeDirectories(t *testing.T) {
	if err := CreateHomeDirectory("relative/path", 0, 0); err == nil {
		t.Errorf("expected an error, got none")
	}
	if err := CreateHomeDirectory("/parent/does/not/exist", 0, 0); err == nil {
		t.Errorf("expected an error, got none")
	}
	if err := RenameHomeDirectory("/ok", "relative/path"); err == nil {
		t.Errorf("expected an error, got none")
	}
	if err := RenameHomeDirectory("/does/not/exist", "/ok"); err == nil {
		t.Errorf("expected an error, got none")
	}
}

func TestMissingMkdirPermissions(t *testing.T) {
	uid := os.Getuid()
	if uid == 0 {
		t.Skipf("skipping tests that could modify /home")
	}
	err := CreateHomeDirectory("/home/best-wishes", nobodyUid, nobodyUid)
	if err == nil {
		t.Errorf("expected an error, got none")
	}
}

func TestMissingChownPermissions(t *testing.T) {
	uid := os.Getuid()
	if uid == 0 {
		t.Skipf("skipping tests that expect a nonroot user")
	}
	tmpHome := t.TempDir()
	_ = os.Remove(tmpHome)
	if err := CreateHomeDirectory(tmpHome, nobodyUid, nobodyUid); err == nil {
		t.Errorf("expected an error, got none")
	}
	// Empty /etc/skel path.
	tmpHome = t.TempDir()
	_ = os.Remove(tmpHome)
	err := CreateHomeDirectoryFromSkeleton(tmpHome, nobodyUid, nobodyUid,
		t.TempDir())
	if err == nil {
		t.Errorf("expected an error, got none")
	}
}

func TestCreateHomeDirectoryFromSkeleton(t *testing.T) {
	// Populate a skeleton directory with a sample file, directory, and a
	// symlink that should test correct chown() behaviour.
	tmpSkel := t.TempDir()
	_ = os.WriteFile(tmpSkel+"/file.txt", []byte("content"), 0644)
	_ = os.MkdirAll(tmpSkel+"/subdir", 0755)
	_ = os.WriteFile(tmpSkel+"/subdir/file.txt", []byte("subcontent"), 0644)
	_ = os.Symlink("/etc/os-release", tmpSkel+"/symlink.txt")
	// Verify that we clone this skeleton directory correctly.
	tmpHome := t.TempDir()
	_ = os.Remove(tmpHome)
	uid, gid := os.Getuid(), os.Getgid()
	err := CreateHomeDirectoryFromSkeleton(tmpHome, uid, gid, tmpSkel)
	if err != nil {
		t.Errorf("expected no error, got : %v", err)
	}
	content, err := os.ReadFile(tmpHome + "/file.txt")
	if err != nil {
		t.Errorf("failed to read copied file: %v", err)
	}
	if string(content) != "content" {
		t.Errorf("unexpected content: %q", string(content))
	}
	content, err = os.ReadFile(tmpHome + "/subdir/file.txt")
	if err != nil {
		t.Errorf("failed to read copied file: %v", err)
	}
	if string(content) != "subcontent" {
		t.Errorf("unexpected content: %q", string(content))
	}
	info, err := os.Lstat(tmpHome + "/symlink.txt")
	if err != nil {
		t.Errorf("expected no error, got : %v", err)
	}
	if info.Mode()&os.ModeSymlink == 0 {
		t.Errorf("expected a symlink, got none: %v", info.Mode())
	}
}
