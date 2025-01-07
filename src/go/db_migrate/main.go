/*
* main.go
*
* Copyright (C) 2024 by Posit Software, PBC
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
	"errors"
	"flag"
	"fmt"
	"os"
	"os/user"
)

func main() {
  flag.Parse()

  options, sqlite3, postgres, err := Prepare()
  if (err != nil) {
    err = errors.New(fmt.Sprintf("could not prepare database connections for migration: %v", err))
    fmt.Println(err)
    os.Exit(1)
  }

  state := NewMigrationState(options, sqlite3, postgres) 
  logFilePath := options.LogFile
  logFile, err := os.Create(logFilePath)
  if err != nil {
    fmt.Println(errors.New(fmt.Sprintf("could not create log file: %v", logFilePath)))
    os.Exit(1)
  }

  currU, err := user.Current()
  if (err != nil) {
    fmt.Println(errors.New("could not get current user"))
    os.Exit(1)
  }
  username := currU.Username

  state.log = func(a ...any) { LogPrintln(logFile, username, a...) }
  defer logFile.Close()

  err = state.Prepare()
  if err != nil {
    state.log("An error occurred during preparation:")
    state.log(err)
    os.Exit(2)
  }

  err = state.Migrate()
  if err != nil {
    state.log("An error occurred during row migration:")
    state.log(err)
    os.Exit(2)
  }

  err = state.Verify()
  if err != nil {
    state.log("An error occurred during verification:")
    state.log(err)
    os.Exit(2)
  }
}
