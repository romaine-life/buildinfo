//go:build !windows

package buildinfo

import (
	"os"
	"path/filepath"
)

func executable() (string, error) {
	exe, err := os.Executable()
	if err != nil {
		return "", err
	}
	return filepath.EvalSymlinks(exe)
}
