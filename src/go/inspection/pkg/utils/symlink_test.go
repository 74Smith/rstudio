package utils

import (
	"os"
	"path/filepath"
	"testing"

	"github.com/stretchr/testify/assert"
)

func TestResolveSymlink(t *testing.T) {
	// Create a temporary directory for test files
	tempDir, err := os.MkdirTemp("", "symlink-test")
	assert.NoError(t, err)
	defer os.RemoveAll(tempDir)

	// Create a real file
	realFilePath := filepath.Join(tempDir, "real-file")
	err = os.WriteFile(realFilePath, []byte("test content"), 0644)
	assert.NoError(t, err)

	// Create first-level symlink
	firstLinkPath := filepath.Join(tempDir, "first-link")
	err = os.Symlink(realFilePath, firstLinkPath)
	assert.NoError(t, err)

	// Create second-level symlink
	secondLinkPath := filepath.Join(tempDir, "second-link")
	err = os.Symlink(firstLinkPath, secondLinkPath)
	assert.NoError(t, err)

	maxSymlinkDepth := 10

	t.Run("Non-symlink file", func(t *testing.T) {
		rootPath, chain, err := ResolveSymlink(realFilePath, maxSymlinkDepth)
		assert.NoError(t, err)
		assert.Equal(t, realFilePath, rootPath)
		assert.Equal(t, []string{realFilePath}, chain)
	})

	t.Run("Single level symlink", func(t *testing.T) {
		rootPath, chain, err := ResolveSymlink(firstLinkPath, maxSymlinkDepth)
		assert.NoError(t, err)
		assert.Equal(t, realFilePath, rootPath)
		assert.Equal(t, []string{firstLinkPath, realFilePath}, chain)
	})

	t.Run("Multi-level symlink", func(t *testing.T) {
		rootPath, chain, err := ResolveSymlink(secondLinkPath, maxSymlinkDepth)
		assert.NoError(t, err)
		assert.Equal(t, realFilePath, rootPath)
		assert.Equal(t, []string{secondLinkPath, firstLinkPath, realFilePath}, chain)
	})

	t.Run("Non-existent file", func(t *testing.T) {
		_, _, err := ResolveSymlink(filepath.Join(tempDir, "non-existent"), maxSymlinkDepth)
		assert.Error(t, err)
	})

	t.Run("Symlink loop", func(t *testing.T) {
		// Create symlinks that form a loop
		loopDir := filepath.Join(tempDir, "loop-dir")
		err = os.Mkdir(loopDir, 0755)
		assert.NoError(t, err)

		// Create the first symlink
		link1Path := filepath.Join(loopDir, "link1")
		link2Path := filepath.Join(loopDir, "link2")

		// First create link2 pointing to link1 (which doesn't exist yet)
		err = os.Symlink(link1Path, link2Path)
		assert.NoError(t, err)

		// Then create link1 pointing to link2, completing the loop
		err = os.Symlink(link2Path, link1Path)
		assert.NoError(t, err)

		// Now resolve the loop - it should not hang
		_, chain, err := ResolveSymlink(link1Path, maxSymlinkDepth)

		// Verify that it terminated with an error
		assert.Error(t, err)
		assert.Contains(t, err.Error(), "maximum symlink depth exceeded")

		// Chain length should be maxSymlinkDepth + 1 (original + max depth followed)
		assert.Len(t, chain, maxSymlinkDepth+1)

		// First element should be our starting point
		assert.Equal(t, link1Path, chain[0])
	})
}
