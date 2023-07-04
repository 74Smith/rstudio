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

import { getNumericEnvVar } from '../../main/utils';
import { logger } from '../logger';

enum TimeThreshold {
  WarningWindowDays = 15,
  GracePeriodDays = 30,
}

/**
 * Checks whether the license is "near to expiration". If the number of days
 * left in the license is greater than the warning window, then the license
 * is considered not near to expiration and we should not show a warning.
 * @param daysLeft The number of days left in the license
 * @returns Whether the license is near to expiration
 */
export function isNearToExpiration(daysLeft: number): boolean {
  return daysLeft <= getWarningWindowDays();
}

/**
 * Checks whether the license is within the grace period.
 * @param daysLeft Number of days left in license
 * @param expiration Expiration date of license, in ms since epoch
 * @returns Whether the license is within the grace period
 */
export function isWithinGracePeriod(daysLeft: number, expiration: number): boolean {
  if (daysLeft > 0) {
    // License still active
    return true;
  } else {
    // License expired. How many days ago?
    const msSinceExpiry = now().getTime() - expiration;
    if (msSinceExpiry < 0) {
      // License expired in the future?! This shouldn't happen.
      // Log an error and assume the license is expired.
      logger().logError('License expired in the future...');
      return false;
    }
    const daysSinceExpiry = msToDays(msSinceExpiry);
    return daysSinceExpiry <= TimeThreshold.GracePeriodDays;
  }
}

function now(): Date {
  return new Date();
}

/**
 * Converts milliseconds to days.
 * @param ms Number of milliseconds
 * @returns Milliseconds converted to days
 */
export function msToDays(ms: number): number {
  // ms / seconds / minutes / hours / days
  return ms / 1000 / 60 / 60 / 24;
}

/**
 * Uses the higher value between the default warning window days and
 * the environment variable, to prevent users from setting a warning
 * window that is smaller than the default.
 * @returns The number of days before license expiration to show a warning.
 */
function getWarningWindowDays(): number {
  const envVarOrDefault =
    getNumericEnvVar('RSTUDIO_DESKTOP_LICENSE_WARNING_WINDOW_DAYS') ?? TimeThreshold.WarningWindowDays;
  return Math.max(envVarOrDefault, TimeThreshold.WarningWindowDays);
}
