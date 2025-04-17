/*
 * validate_test.go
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
package api

import (
	"testing"

	"gopkg.in/check.v1"
	lc "github.com/rstudio/rstudio-pro/src/go/admin_ui/launcherclient"
	ve "github.com/rstudio/rstudio-pro/src/go/admin_ui/values/validation_errors"
)

type ApiSuite struct{}

func (s *ApiSuite) TestTranslateLoadError(c *check.C) {
	errs, err := lc.ParseReloadErrors([]byte(`[{
		"cluster": "foo",
		"errorType": "Load",
		"errorMessage": "test"
	}]`))
	c.Assert(err, check.IsNil)

	res := translateReloadErrors(errs)
	c.Check(res.Level, check.Equals, ve.Error)
	c.Check(res.Type, check.Equals, ve.LauncherLoad)
	c.Check(res.Message, check.Equals, "When reloading cluster 'foo': test")
}

func (s *ApiSuite) TestTranslateSaveWarning(c *check.C) {
	errs, err := lc.ParseReloadErrors([]byte(`[{
		"cluster": "foo",
		"errorType": "Save",
		"errorMessage": "test"
	}]`))
	c.Assert(err, check.IsNil)

	res := translateReloadErrors(errs)
	c.Check(res.Level, check.Equals, ve.Warning)
	c.Check(res.Type, check.Equals, ve.LauncherSave)
	c.Check(res.Message, check.Equals, "When reloading cluster 'foo': test")
}

func (s *ApiSuite) TestTranslateTwoValidateErrors(c *check.C) {
	errs, err := lc.ParseReloadErrors([]byte(`[{
		"cluster": "foo",
		"errorType": "Validate",
		"errorMessage": "test"
	}, {
		"cluster": "bar",
		"errorType": "Validate",
		"errorMessage": "other"
	}]`))
	c.Assert(err, check.IsNil)

	res := translateReloadErrors(errs)
	c.Check(res.Level, check.Equals, ve.Error)
	c.Check(res.Type, check.Equals, ve.LauncherValidate)
	c.Check(res.Message, check.Equals, "When reloading cluster 'foo': test\nWhen reloading cluster 'bar': other")
}

func (s *ApiSuite) TestTranslateMixedErrors(c *check.C) {
	errs, err := lc.ParseReloadErrors([]byte(`[{
		"cluster": "foo",
		"errorType": "Unknown",
		"errorMessage": "test"
	}, {
		"cluster": "bar",
		"errorType": "Save",
		"errorMessage": "other"
	}]`))
	c.Assert(err, check.IsNil)

	res := translateReloadErrors(errs)
	c.Check(res.Level, check.Equals, ve.Error)
	c.Check(res.Type, check.Equals, ve.LauncherGeneric)
	c.Check(res.Message, check.Equals, "When reloading cluster 'foo': test\nWhen reloading cluster 'bar': other")
}

func TestApi(t *testing.T) {
	_ = check.Suite(&ApiSuite{})
	check.TestingT(t)
}
