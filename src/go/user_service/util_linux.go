//go:build linux

package main

import (
	"fmt"
	"log/slog"

	"kernel.org/pub/linux/libs/security/libcap/cap"
)

// On Linux, we can use fine-grained capabilities rather than root.
func raisePrivileges(lgr *slog.Logger) error {
	caps := []cap.Value{cap.CHOWN, cap.DAC_OVERRIDE}
	cur := cap.GetProc()
	lgr.Debug("Started with capability set", "caps", cur.String())
	for _, c := range caps {
		if on, _ := cur.GetFlag(cap.Permitted, c); !on {
			return fmt.Errorf("missing required capability: %s", c)
		}
	}
	set := cap.NewSet()
	if err := set.SetFlag(cap.Permitted, true, caps...); err != nil {
		return err
	}
	if err := set.SetFlag(cap.Effective, true, caps...); err != nil {
		return err
	}
	if err := set.SetProc(); err != nil {
		return err
	}
	lgr.Info("Running with capability set", "caps", cap.GetProc().String())
	return nil
}
