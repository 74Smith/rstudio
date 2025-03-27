/*
 * launcherclient_test.go
 *
 * Copyright (C) 2025 by Posit Software, PBC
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

package launcherclient

import (
	"testing"

	"gopkg.in/check.v1"
)

type LauncherClientSuite struct{}

func (s *LauncherClientSuite) TestLauncherDefaultUnixSocket(c *check.C) {
	ini := []byte("")
	lc, err := NewLauncherClientFromConfig(ini)
	c.Assert(err, check.IsNil)
	c.Check(lc.BaseUrl, check.Equals, "http://unix")
	c.Check(lc.SocketPath, check.Equals, "/var/run/rstudio-server/rserver-launcher.socket")
}

func (s *LauncherClientSuite) TestLauncherAlternateUnixSocket(c *check.C) {
	ini := []byte("server-data-dir=/tmp")
	lc, err := NewLauncherClientFromConfig(ini)
	c.Assert(err, check.IsNil)
	c.Check(lc.BaseUrl, check.Equals, "http://unix")
	c.Check(lc.SocketPath, check.Equals, "/tmp/rserver-launcher.socket")
}

func (s *LauncherClientSuite) TestLauncherHttp(c *check.C) {
	ini := []byte("launcher-port=5559")
	lc, err := NewLauncherClientFromConfig(ini)
	c.Assert(err, check.IsNil)
	c.Check(lc.BaseUrl, check.Equals, "http://localhost:5559")
}

func (s *LauncherClientSuite) TestLauncherHttps(c *check.C) {
	ini := []byte("launcher-port=5559\nlauncher-use-ssl=1")
	lc, err := NewLauncherClientFromConfig(ini)
	c.Assert(err, check.IsNil)
	c.Check(lc.BaseUrl, check.Equals, "https://localhost:5559")
}

func (s *LauncherClientSuite) TestLauncherBadPort(c *check.C) {
	ini := []byte("launcher-port=abc")
	_, err := NewLauncherClientFromConfig(ini)
	c.Check(err, check.NotNil)

	ini = []byte("launcher-port=99999")
	_, err = NewLauncherClientFromConfig(ini)
	c.Check(err, check.NotNil)

	ini = []byte("launcher-port=-1")
	_, err = NewLauncherClientFromConfig(ini)
	c.Check(err, check.NotNil)
}

func (s *LauncherClientSuite) TestParseReloadSuccess(c *check.C) {
	errs, err := ParseReloadErrors([]byte("{}"))
	c.Assert(err, check.IsNil)
	c.Check(len(errs), check.Equals, 0)
}

func (s *LauncherClientSuite) TestParseReloadError(c *check.C) {
	errs, err := ParseReloadErrors([]byte(`[{
		"cluster": "foo",
		"errorType": "FATAL",
		"errorMessage": "test"
	}]`))
	c.Assert(err, check.IsNil)
	c.Check(len(errs), check.Equals, 1)
	c.Check(errs[0].Cluster, check.Equals, "foo")
	c.Check(errs[0].ErrorType, check.Equals, "FATAL")
	c.Check(errs[0].ErrorMessage, check.Equals, "test")
}

func (s *LauncherClientSuite) TestParseReloadInvalid(c *check.C) {
	_, err := ParseReloadErrors([]byte(`{"success":false}`))
	c.Check(err, check.NotNil)
}

func (s *LauncherClientSuite) TestParseReloadMalformed(c *check.C) {
	_, err := ParseReloadErrors([]byte("OK"))
	c.Check(err, check.NotNil)
}

func TestLauncherClient(t *testing.T) {
	_ = check.Suite(&LauncherClientSuite{})
	check.TestingT(t)
}
