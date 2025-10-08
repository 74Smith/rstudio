package utils

import (
	"errors"
	"os"
	"path/filepath"
)

// SymlinkResolverFunc is a function type for resolving symbolic links
// It follows symlinks recursively until a non-symlink target is found
// and returns the final target path and the full resolution chain
type SymlinkResolverFunc func(path string, maxSymlinkDepth int) (string, []string, error)

// ResolveSymlink follows symlinks recursively until a non-symlink target is found.
// It returns the final target path and the full resolution chain.
func ResolveSymlink(path string, maxSymlinkDepth int) (string, []string, error) {
	chain := []string{path}
	currentPath := path

	for {
		fileInfo, err := os.Lstat(currentPath)
		if err != nil {
			return "", nil, err
		}

		if fileInfo.Mode()&os.ModeSymlink == 0 {
			return currentPath, chain, nil
		}

		target, err := os.Readlink(currentPath)
		if err != nil {
			return "", nil, err
		}

		if !filepath.IsAbs(target) {
			target = filepath.Join(filepath.Dir(currentPath), target)
		}

		chain = append(chain, target)
		currentPath = target

		if len(chain) > maxSymlinkDepth {
			err = errors.New("maximum symlink depth exceeded, possible loop detected")
			return "", chain, err
		}
	}
}
