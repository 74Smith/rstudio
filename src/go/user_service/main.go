/*
 * main.go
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
