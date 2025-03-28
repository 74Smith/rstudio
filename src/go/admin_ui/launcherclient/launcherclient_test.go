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
	"crypto"
	"crypto/rsa"
	"crypto/sha256"
	"encoding/base64"
	"log/slog"
	"testing"
	"time"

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

func (s *LauncherClientSuite) TestParseReloadError(c *check.C) {
	errs, err := ParseReloadErrors([]byte(`[{
		"cluster": "foo",
		"errorType": "Validate",
		"errorMessage": "test"
	}]`))
	c.Assert(err, check.IsNil)
	c.Check(len(errs), check.Equals, 1)
	c.Check(errs[0].Cluster, check.Equals, "foo")
	c.Check(errs[0].ErrorType, check.Equals, ErrValidate)
	c.Check(errs[0].ErrorMessage, check.Equals, "test")
}

func (s *LauncherClientSuite) TestLoadKey(c *check.C) {
	// This will panic if the key cannot be constructed
	key := getLauncherKey()
	c.Assert(key, check.NotNil)
	// The key is a 2048-bit RSA key
	c.Check(key.D.BitLen(), check.Equals, 2048)
	c.Check(key.PublicKey.N.BitLen(), check.Equals, 2048)
}

func (s *LauncherClientSuite) TestSignPayload(c *check.C) {
	date := FormatDate(time.Unix(0, 0))
	slog.Error(date)
	body := []byte("hello world")
	signature, err := signPayload(date, body)
	c.Assert(err, check.IsNil)
	expectedSignature := "lgoIpxbUQfe/eQWhpwFl8Y5O0Sq/SrbGqtt9Ax7f96u+8mGY3JJke9cWe+i4MHZ2rC+BO3p6soCdiK+W" +
		"MH9yp/ee8PwmS3M+gWIk7Mt6cQF8Sn8KZvvX408yOmed0NLg75CuxipHLfAjlmY2nyesf6B6eJp1FSXNOf2/t4fwPtaji4ZLdMq" +
		"5sROSDRNY6OhR9FyokWF0bDWQcaITqORsXXrXJmOVD4sKR4mqU9JeKiEo8lG+6bNOfA1Z74X+Ff1YyME4eHkOHNcYSYCn5MO+D4" +
		"ejjvnWFChv1zEDg5ZuKIiNGi8tTVoitCzvtwERaQ22XmJPRKkcNISSM9b5qGrLuA=="
	c.Check(signature, check.Equals, expectedSignature)
	payload := append(append([]byte(date), '\n'), body...)
	hash := sha256.Sum256(payload)
	signatureBytes, err := base64.StdEncoding.DecodeString(signature)
	c.Assert(err, check.IsNil)
	err = rsa.VerifyPKCS1v15(&getLauncherKey().PublicKey, crypto.SHA256, hash[:], signatureBytes)
	c.Check(err, check.IsNil)
}

func TestLauncherClient(t *testing.T) {
	_ = slog.SetLogLoggerLevel(slog.LevelError)
	_ = check.Suite(&LauncherClientSuite{})
	check.TestingT(t)
}
