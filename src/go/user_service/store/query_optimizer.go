/*
 * query_optimizer.go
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

package store

import (
	"strconv"
	"strings"

	"github.com/imulab/go-scim/pkg/v2/crud/expr"
)

// This function is used to optimize queries by checking the filter to see if
// the database query can be optimized by using either the posix username
// or the posix user id.  A filter can be optimized if it is a simple
// equality filter on either the posix username or posix user id. If the
// filter can be optimized, the function returns an SQL clause that can
// be used to optimize the query.
func OptimizeQuery(filter string) (string, bool) {

	// parse the filter
	queryClause := ""
	exp, err := expr.CompileFilter(filter)
	if err != nil {
		return "", false
	}
	if exp.Token() == expr.Eq {
		var recurseAttr func(exp *expr.Expression) string
		recurseAttr = func(exp *expr.Expression) string {
			if exp.Next() == nil {
				return exp.Token()
			}
			return exp.Token() + ":" + recurseAttr(exp.Next())
		}
		attribute := recurseAttr(exp.Left())

		switch attribute {
		case UserExtURI + ":posixUserName":
			result := exp.Right().Token()
			result = strings.TrimPrefix(result, "\"")
			result = strings.TrimSuffix(result, "\"")
			queryClause = "posix_name = '" + result + "'"
			return queryClause, true

		case UserExtURI + ":posixUserId":
			rightToken := exp.Right().Token()
			rightToken = strings.TrimPrefix(rightToken, "\"")
			rightToken = strings.TrimSuffix(rightToken, "\"")
			userId, err := strconv.ParseInt(rightToken, 10, 64)
			if err == nil {
				queryClause = "user_id = " + strconv.FormatInt(userId, 10)
				return queryClause, true
			} else {
				return "", false
			}
		}
	}
	return "", false
}
