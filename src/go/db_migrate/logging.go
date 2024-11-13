/*
* logging.go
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
	"bytes"
	"fmt"
	"io"
	"os/exec"
	"regexp"
	"strings"
	"time"
)

func Reset() {
  print("\x1b[0m")
}

func Bold() {
  print("\x1b[1m")
}

func Gray(s string) string {
  return "\x1b[90m" + s + "\x1b[0m"
}

func Green(s string) string {
  return "\x1b[32m" + s + "\x1b[0m"
}

func Red(s string) string {
  return "\x1b[31m" + s + "\x1b[0m"
}

func Yellow(s string) string {
  return "\x1b[33m" + s + "\x1b[0m"
}

const timestampFormat = "2006-01-02T15:04:05.000000Z"

type Printer func(a ...any)

func LogExec(logFile io.Writer, username string, command string, args ...string) ([]byte, []byte, error) {
  var stdout, stderr bytes.Buffer
  fmt.Fprintln(logFile, fmt.Sprintf("[%s] [%s]", username, time.Now().Format(timestampFormat)), command, strings.Join(args, " "))
  cmd := exec.Command(command, args...)

  cmd.Stdout = &stdout
  cmd.Stderr = &stderr

  err := cmd.Run()
  out := stdout.Bytes()
  errb := stderr.Bytes()
  fmt.Fprintf(logFile,   "[%s] [%s] ┕ %s\n",          username, time.Now().Format(timestampFormat), string(bytes.TrimSpace(out)))
  if len(errb) > 0 {
    fmt.Fprintf(logFile, "[%s] [%s] └ [STDERR] %s\n", username, time.Now().Format(timestampFormat), (bytes.TrimSpace(errb)))
  }
  if (err != nil) {
    fmt.Fprintf(logFile, "[%s] [%s] └ [ERROR]  %s\n", username, time.Now().Format(timestampFormat), err)
  }
  return out, errb, err
}

func LogPrintln(logFile io.Writer, username string, a ...any) {
  // strip ansii escape codes (for formatting)
  re := regexp.MustCompile(`\x1b\[\d+m`)
  var replaced []any
  var truncated []any
  for i, v := range a {
    switch v.(type) {
    case string:
      strVal := v.(string)
      if i == 0 {
        strVal = strings.TrimLeft(strVal, "\n")
      }
      replaced = append(replaced, re.ReplaceAllString(strVal, ""))
      if len(v.(string)) > 512 {
        truncated = append(truncated, fmt.Sprintf("%v...", v.(string)[:512]))
      } else {
        truncated = append(truncated, v)
      }
    default:
      replaced = append(replaced, v)
      truncated = append(truncated, v)
    }
  }
  fmt.Fprintf(logFile, fmt.Sprintf("[%s] [%s] ", username, time.Now().Format(timestampFormat)))
  fmt.Fprintln(logFile, replaced...)
  fmt.Println(truncated...)
}
