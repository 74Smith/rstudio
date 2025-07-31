/*
 * sha512crypt_test.go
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

package api

import (
	"os/exec"
	"strconv"
	"strings"

	"gopkg.in/check.v1"
)

type CryptSuite struct{}

var sha512CryptCases = []struct {
	salt   string
	rounds int
	p      string
	want   string
}{
	// Tests from the reference implementation at
	// https://akkadia.org/drepper/SHA-crypt.txt
	{"saltstring", 5000, "Hello world!", "$6$saltstring$svn8UoSVapNtMuq1ukKS4tPQd8iKwSMHWjl/O817G3uBnIFNjnQJuesI68u4OTLiBFdcbYEdFCoEOfaS35inz1"},
	{"saltstringsaltstring", 10000, "Hello world!", "$6$rounds=10000$saltstringsaltst$OW1/O6BYHV6BcXZu8QVeXbDWra3Oeqh0sbHbbMCVNSnCM/UrjmM0Dp8vOuZeHBy/YTBmSK6H9qs/y3RnOaw5v."},
	{"toolongsaltstring", 5000, "This is just a test", "$6$toolongsaltstrin$lQ8jolhgVRVhY4b5pZKaysCLi0QBxGoNeKQzQ3glMhwllF7oGDZxUhx1yxdYcz/e1JSbq3y6JMxxl8audkUEm0"},
	{"anotherlongsaltstring", 1400, "a very much longer text to encrypt.  This one even stretches over morethan one line.", "$6$rounds=1400$anotherlongsalts$POfYwTEok97VWcjxIiSOjiykti.o/pQs.wPvMxQ6Fm7I6IoYN3CmLs66x9t0oSwbtEW7o7UmJEiDwGqd8p4ur1"},
	{"short", 77777, "we have a short salt string but not a short password", "$6$rounds=77777$short$WuQyW2YR.hBNpjjRhpYD/ifIw05xdfeEyQoMxIXbkvr0gge1a1x3yRULJ5CCaUeOxFmtlcGZelFl5CxtgfiAc0"},
	{"asaltof16chars..", 123456, "a short string", "$6$rounds=123456$asaltof16chars..$BtCwjqMJGx5hrJhZywWvt0RLE8uZ4oPwcelCjmw2kSYu.Ec6ycULevoBK25fs2xXgMNrCzIMVcgEJAstJeonj1"},
	{"roundstoolow", 10, "the minimum number is still observed", "$6$rounds=1000$roundstoolow$kUMsbe306n21p9R.FRkW3IGn.S9NPN0x50YhH1xhLsPuWGsUSklZt58jaTfF4ZEQpyUNGc0dqbpBYYBaHHrsX."},
	// From the output of varios other implementations.
	{"6almHlb9z5TGH.8G", 5000, "catsdogsmice", "$6$6almHlb9z5TGH.8G$c9EiCDnx4e0.cO6Bdkmp0fKUHZIfx5uTT2Q7lx1/rV/O0tm4G48Hv3rW9xyABww7yaiJ16liX5NIb.ItkXAA50"},
	{"oEc3NfWGlMSo2Tt5", 5000, "a", "$6$oEc3NfWGlMSo2Tt5$2WUQRcGkzoC66KgVfQgejL0ttciMei84WoG2thGFswFcz4hYgBxjDct8B5PN1PmHlnHc4RFlsrA/NCfy/6n1L/"},
	{"jI4JlpHb/sgAOk9N", 5000, "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", "$6$jI4JlpHb/sgAOk9N$N6xd9EJ6M00vA/TZHWG7N8sgQFZBAGgGtU0MckKjvMP2A7o6ZXlR8MqWMwa2tSyWt.FcatBCTBmQXtAVTJvin/"},
	{"BaHhISLIHLxsbeBE", 5000, "supersecret", "$6$BaHhISLIHLxsbeBE$c04LDQlatjeWJtoEpjKQbHW38y52e5FCvZiZ9Dk4a7v56bTn53qCZwFY0U5sEpMz0xte1E95ZZvFJC966BzQL1"},
}

// NOTE: We previously tested entropy failure handling by swapping out crypto
// rand.Reader and asserting an error from GenerateSHA512CryptFromPassword. As
// of Go 1.24, any crypto/rand failure results in a fatal panic that cannot be
// recovered or tested in-process. See: https://go.dev/issue/66821
//
// If Go's behavior changes in the future to allow recoverable entropy failures
// again, consider re-adding a test for this scenario.

func (_ *CryptSuite) TestSHA512Crypt(c *check.C) {
	for i, tc := range sha512CryptCases {
		got, err := sha512crypt([]byte(tc.p), []byte(tc.salt), tc.rounds)
		c.Assert(err, check.IsNil, check.Commentf("test case %d", i))
		c.Check(got, check.Equals, tc.want,
			check.Commentf("test case %d", i))
	}
	// The public API.
	_, err := GenerateSHA512CryptFromPassword([]byte("supersecret"))
	c.Check(err, check.IsNil)
	// This is a corner case in the base64 variant never actually
	// encountered by the crypto code but otherwise well-specified.
	out := base64Crypt([]byte("xx"))
	c.Check(string(out), check.Equals, "sV5")
}

// Integration test against OpenSSL's passwd utility with random salts. This
// also serves as a regression test to catch an invalid cast in the original
// implementation.
func (_ *CryptSuite) TestAgainstOpenSSL(c *check.C) {
	_, err := exec.LookPath("openssl")
	if err != nil {
		c.Skip("The 'openssl' utility is not available.")
	}
	password := []byte("supersecret")
	for i := 0; i < 100; i++ {
		got, err := GenerateSHA512CryptFromPassword(password)
		c.Assert(err, check.IsNil)
		// Parse salt from the output, e.g. $6$salt$hash.
		salt := strings.Split(got, "$")[2]
		cmd := exec.Command("openssl", "passwd", "-6", "-salt", salt,
			string(password))
		out, err := cmd.CombinedOutput()
		c.Assert(err, check.IsNil)
		outString := strings.TrimSpace(string(out))
		c.Check(got, check.Equals, outString)
	}
}

// Integration test against the mkpasswd utility, which is a direct frontend for
// crypt(3) and serves as a final compatibility check.
func (_ *CryptSuite) TestAgainstMkpasswd(c *check.C) {
	_, err := exec.LookPath("mkpasswd")
	if err != nil {
		c.Skip("The 'mkpasswd' utility is not available.")
	}
	// Check if the version of mkpasswd supports SHA-512 encryption mode
	// and skip the test if it doesn't.
	cmd := exec.Command("mkpasswd", "-m", "sha-512", "-s", "test")
	_, err = cmd.CombinedOutput()
	if err != nil {
		c.Skip("The 'mkpasswd' utility does not support SHA-512 encryption mode.")
	}
	for i, tc := range sha512CryptCases {
		// mkpasswd regards these cases as invald input rather than
		// silently fixing them.
		if tc.rounds < 1000 || len(tc.salt) < 8 {
			continue
		}
		salt := tc.salt
		if len(tc.salt) > 16 {
			salt = tc.salt[:16]
		}
		args := []string{"-m", "sha-512", "-S", salt, "-s"}
		if tc.rounds != 5000 {
			args = append(args, "-R", strconv.Itoa(tc.rounds))
		}
		cmd := exec.Command("mkpasswd", args...)
		pipe, err := cmd.StdinPipe()
		c.Assert(err, check.IsNil)
		_, err = pipe.Write([]byte(tc.p))
		c.Assert(err, check.IsNil)
		err = pipe.Close()
		c.Assert(err, check.IsNil)
		got, err := cmd.CombinedOutput()
		c.Check(err, check.IsNil, check.Commentf("test case %d", i))
		c.Check(string(got), check.Equals, tc.want+"\n",
			check.Commentf("test case %d", i))
	}
}
