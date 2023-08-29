/*
 * license-utils.test.ts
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

import { describe } from 'mocha';
import { assert } from 'chai';

import { isNearToExpiration, isWithinGracePeriod, msToDays } from '../../../../src/core/activation/license-utils';
import { setenv, unsetenv } from '../../../../src/core/environment';

describe('license-utils', () => {
  const toMs = (days: number) => days * 1000 * 60 * 60 * 24;

  describe('isNearToExpiration', () => {
    it('returns correct value based on warning threshold days', () => {
      const warningThresholdDays = 20;
      setenv('RSTUDIO_DESKTOP_LICENSE_WARNING_WINDOW_DAYS', warningThresholdDays.toString());
      const daysAndExpected = [
        { days: warningThresholdDays - 1, expected: true }, // less than threshold
        { days: warningThresholdDays, expected: true }, // equal to threshold
        { days: warningThresholdDays + 1, expected: false }, // greater than threshold
      ];
      daysAndExpected.forEach(({ days, expected }) => {
        assert.equal(isNearToExpiration(days), expected);
      });
      unsetenv('RSTUDIO_DESKTOP_LICENSE_WARNING_WINDOW_DAYS');
    });
  });

  describe('isWithinGracePeriod', () => {
    it('returns true when daysLeft > 0', () => {
      const daysLeft = 1;
      const expiration = 0;
      assert.isTrue(isWithinGracePeriod(daysLeft, expiration));
    });
    it('returns true when daysLeft = 0 and within grace period', () => {
      const daysLeft = 0;
      const expiration = new Date().getTime() - toMs(29);
      assert.isTrue(isWithinGracePeriod(daysLeft, expiration));
    });
    it('returns false when daysLeft = 0 and outside grace period', () => {
      const daysLeft = 0;
      const expiration = new Date().getTime() - toMs(31);
      assert.isFalse(isWithinGracePeriod(daysLeft, expiration));
    });
    it('returns false when expiration is in the future', () => {
      const daysLeft = 0;
      const expiration = new Date().getTime() + toMs(1);
      assert.isFalse(isWithinGracePeriod(daysLeft, expiration));
    });
  });

  describe('msToDays', () => {
    it('returns correct number of days', () => {
      const msAndDays = [
        { ms: toMs(2), days: 2 },
        { ms: toMs(-10), days: -10 },
        { ms: toMs(0.5), days: 0.5 },
      ];
      msAndDays.forEach(({ ms, days }) => {
        assert.equal(msToDays(ms), days);
      });
    });
  });
});
