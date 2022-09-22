/*
 * Formatter.test.ts
 *
 * Copyright (C) 2022 by Posit Software, PBC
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

import Formatter from './Formatter';

test('format timestamp to locale, both seconds and milliseconds', () => {
  // 2021/11/09 in ms
  const fixedTs = 1636490106805; 
  
  const msFormatterEN = new Formatter().formatTime(false, 'en-US');
  const msFormatterUK = new Formatter().formatTime(false, 'en-UK');

  const sFormatterEN = new Formatter().formatTime(true, 'en-US');
  const sFormatterUK = new Formatter().formatTime(true, 'en-UK');
  
  expect(msFormatterEN(fixedTs)).toBe('11/9/2021');
  expect(msFormatterUK(fixedTs)).toBe('09/11/2021');

  expect(sFormatterEN(fixedTs / 1000)).toBe('11/9/2021');
  expect(sFormatterUK(fixedTs / 1000)).toBe('09/11/2021');
});

test('format ISOString to locale, both seconds and milliseconds', () => {
  const isoString = '2021-12-01T18:12:35.176597Z';
  
  const msFormatterEN = new Formatter().formatTime(false, 'en-US');
  const msFormatterUK = new Formatter().formatTime(false, 'en-UK');

  const sFormatterEN = new Formatter().formatTime(true, 'en-US');
  const sFormatterUK = new Formatter().formatTime(true, 'en-UK');
  
  expect(msFormatterEN(isoString)).toBe('12/1/2021');
  expect(msFormatterUK(isoString)).toBe('01/12/2021');

  expect(sFormatterEN(isoString)).toBe('12/1/2021');
  expect(sFormatterUK(isoString)).toBe('01/12/2021');

});

test('test that invalid date input string input does not create a valid date', () => {
  const isoString = 'not an ISO string';
  
  const msFormatterEN = new Formatter().formatTime(false, 'en-US');

  const sFormatterEN = new Formatter().formatTime(true, 'en-US');
  
  expect(msFormatterEN(isoString)).toBe('Invalid Date');
  expect(sFormatterEN(isoString)).toBe('Invalid Date');

});

test('test that undefined or empty date input string returns an empty string', () => {
  const msFormatterEN = new Formatter().formatTime(false, 'en-US');

  const sFormatterEN = new Formatter().formatTime(true, 'en-US');
  
  expect(msFormatterEN('')).toBe('');
  expect(sFormatterEN('')).toBe('');

  /* eslint-disable @typescript-eslint/no-explicit-any */
  expect(msFormatterEN(undefined as any)).toBe('');
  expect(sFormatterEN(undefined as any)).toBe('');
  /* eslint-enable @typescript-eslint/no-explicit-any */

});

test('fomatter "is today" check function', () => {
  // 2021/11/09 in ms
  const fixedTs = 1636490106805; 

  const nowTs = Date.now();

  const isToday = new Formatter().formatToday();

  expect(isToday(fixedTs)).toBe(false);
  expect(isToday(nowTs)).toBe(true);

});

test('format size for human-readable storage sizes', () => {
  
  const formatter = new Formatter().formatSize();
  
  expect(formatter(256)).toBe('256 B');
  expect(formatter(2048)).toBe('2 KB');
  expect(formatter(2097152)).toBe('2 MB');
  expect(formatter(2147483648)).toBe('2 GB');
  expect(formatter(2199023255552)).toBe('2 TB');
  expect(formatter(2251799813685248)).toBe('2 PB');

});

// DisplayModel already tests the formatter's "apply" function indirectly
