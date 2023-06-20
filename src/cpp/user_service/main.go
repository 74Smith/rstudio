// Copyright 2022 Posit Software, PBC

package main

import (
	"fmt"
	"log"
	"os"
	"time"

	"github.com/rstudio/rstudio-pro/src/go/user_service/cmd"
)

type logWriter struct{}

// Emulate the existing log format of Workbench.
func (lw *logWriter) Write(bs []byte) (int, error) {
	ts := time.Now().UTC().Format(time.RFC3339)
	return fmt.Printf("%s [rserver-scim] %s", ts, string(bs))
}

func main() {
	log.SetFlags(0)
	log.SetOutput(new(logWriter))

	if err := cmd.NewRootCommand().Execute(); err != nil {
		os.Exit(1)
	}
}
