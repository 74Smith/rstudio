/*
 * license-utils.ts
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

enum TimeThreshold {
  WarningWindowDays = 15,
  GracePeriodDays = 30,
}

export function daysLeftStr(daysLeft: number): string {
  // TODO: this needs to work with i18n
  return `${daysLeft} day${daysLeft > 1 ? 's' : ''}`;
}

export function isNearToExpiration(daysLeft: number): boolean {
  return daysLeft <= TimeThreshold.WarningWindowDays;
}

export function isWithinGracePeriod(daysLeft: number, expiration: number): boolean {
  if (daysLeft > 0) {
    // License still active
    return true;
  } else {
    const timeUntilExpiry = expiration - dateInMs(now());
    const daysExpired = msToDays(timeUntilExpiry);
    return daysExpired <= TimeThreshold.GracePeriodDays;
  }
}

function now(): Date {
  return new Date();
}

function dateInMs(date: Date): number {
  return date.getMilliseconds();
}

function msToDays(ms: number): number {
  // ms / seconds / minutes / hours / days
  // ensure fractional days below 1 are reported as 1
  return Math.max(ms / 60 / 60 / 60 / 24, 1);
}
