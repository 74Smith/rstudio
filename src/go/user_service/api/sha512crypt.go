/*
 * sha512crypt.go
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
	"crypto/rand"
	"crypto/sha512"
	"fmt"
	"hash"
)

// GenerateSHA512CryptFromPassword implements sha512crypt password hashing with
// a similar API to x/crypto/bcrypt. It should only be used on older systems
// that do not support bcrypt for C library crypt() calls.
func GenerateSHA512CryptFromPassword(password []byte) (string, error) {
	salt := make([]byte, 12)
	// As of Go 1.24, rand.Read() aborts rather than returning an error.
	// See: https://go.dev/issue/66821
	_, _ = rand.Read(salt)
	saltString := base64Crypt(salt)
	return sha512crypt(password, saltString, 5000)
}

// Base64 variant encoding alphabet.
var b64enc = []byte("./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz")

// Encodes a byte string using the sha512crypt base64 variant, which differs
// from standard base64 not only in the encoding alphabet but also in its
// byte-packing algorithm (so base64.NewEncoding() cannot be used).
//
// This function uses a similar style to the base64 encoding implementation in
// the Go standard library, see: src/encoding/base64/base64.go
func base64Crypt(src []byte) []byte {
	dst := make([]byte, (len(src)*8+5)/6)
	n := (len(src) / 3) * 3
	i, j := 0, 0
	for i < n {
		val := uint(src[i+0]) | uint(src[i+1])<<8 | uint(src[i+2])<<16
		dst[j+0] = b64enc[val&0x3F]
		dst[j+1] = b64enc[val>>6&0x3F]
		dst[j+2] = b64enc[val>>12&0x3F]
		dst[j+3] = b64enc[val>>18&0x3F]
		i += 3
		j += 4
	}
	// Default: no remainder, return dst without further writes.
	switch len(src) - i {
	case 1:
		val := uint(src[i+0])
		dst[j+0] = b64enc[val&0x3F]
		dst[j+1] = b64enc[val>>6&0x3F]
	case 2:
		val := uint(src[i+0]) | uint(src[i+1])<<8
		dst[j+0] = b64enc[val&0x3F]
		dst[j+1] = b64enc[val>>6&0x3F]
		dst[j+2] = b64enc[val>>12&0x3F]
	}
	return dst
}

// Byte group indices; see the table in step 22.e. from
// https://akkadia.org/drepper/SHA-crypt.txt
var indices = [64]uint{
	42, 21, 0,
	1, 43, 22,
	23, 2, 44,
	45, 24, 3,
	4, 46, 25,
	26, 5, 47,
	48, 27, 6,
	7, 49, 28,
	29, 8, 50,
	51, 30, 9,
	10, 52, 31,
	32, 11, 53,
	54, 33, 12,
	13, 55, 34,
	35, 14, 56,
	57, 36, 15,
	16, 58, 37,
	38, 17, 59,
	60, 39, 18,
	19, 61, 40,
	41, 20, 62,
	63,
}

// Step-by-step implementation based on the reference from
// https://akkadia.org/drepper/SHA-crypt.txt
func sha512crypt(password []byte, salt []byte, rounds int) (string, error) {
	var i int
	var hash hash.Hash
	// Emulate the behaviour of other implementations.
	if len(salt) > 16 {
		salt = salt[:16]
	}
	if rounds < 1000 {
		rounds = 1000
	}
	// 4-8. Compute digest B.
	hash = sha512.New()
	hash.Write(password)
	hash.Write(salt)
	hash.Write(password)
	b := hash.Sum(nil)
	// 1-3. Compute digest A.
	hash = sha512.New()
	hash.Write(password)
	hash.Write(salt)
	// 9-10. Write blocks of B into A.
	for i = 0; (i + 64) <= len(password); i += 64 {
		hash.Write(b)
	}
	hash.Write(b[:len(password)-i])
	// 11. Write the password or digest B into A depending on a bitmask of
	// the password at each byte.
	byteLen := len(password)
	for byteLen != 0 {
		if (byteLen & 1) != 0 {
			hash.Write(b)
		} else {
			hash.Write(password)
		}
		byteLen = byteLen >> 1
	}
	// 12. Finish digest A.
	a := hash.Sum(nil)
	// 13-15. Compute digest DP.
	hash = sha512.New()
	for i := 0; i < len(password); i++ {
		hash.Write(password)
	}
	dp := hash.Sum(nil)
	// 16. Produce byte sequence P.
	p := make([]byte, len(password))
	for i = 0; (i + 64) <= len(password); i += 64 {
		copy(p[i:], dp)
	}
	copy(p[i:], dp)
	// 17-19. Compute digest DS.
	hash = sha512.New()
	times := 16 + int(a[0])
	for i := 0; i < times; i++ {
		hash.Write(salt)
	}
	ds := hash.Sum(nil)
	// 20. Produce byte sequence S. The original algorithm uses the same
	// 64-byte chunking as P, but since salts can never be longer than 16
	// bytes this never actually takes effect and we skip it. This matches
	// the behaviour of the other implementations I tested.
	s := make([]byte, len(salt))
	copy(s, ds)
	// 21. Compute the final digest, C.
	c := a
	for i := 0; i < rounds; i++ {
		hash = sha512.New()
		if (i & 1) != 0 {
			hash.Write(p)
		} else {
			hash.Write(c)
		}
		if (i % 3) != 0 {
			hash.Write(s)
		}
		if (i % 7) != 0 {
			hash.Write(p)
		}
		if (i & 1) == 0 {
			hash.Write(p)
		} else {
			hash.Write(c)
		}
		c = hash.Sum(nil)
	}
	// 22. Produce the output string.
	shuffled := make([]byte, len(c))
	for i, index := range indices {
		shuffled[i] = c[index]
	}
	encoded := base64Crypt(shuffled)
	if rounds == 5000 {
		return fmt.Sprintf("$6$%s$%s", salt, encoded), nil
	}
	return fmt.Sprintf("$6$rounds=%d$%s$%s", rounds, salt, encoded), nil
}
