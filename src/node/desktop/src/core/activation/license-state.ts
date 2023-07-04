/*
 * license-state.ts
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

import i18next from 'i18next';
import { logger } from '../logger';
import { isNearToExpiration, isWithinGracePeriod } from './license-utils';

export enum LicenseStatus {
  Unknown = 'unknown',
  LicenseActivated = 'activated',
  LicenseEvaluation = 'evaluation',
  LicenseExpired = 'expired',
}

export enum LicenseTrialType {
  NONE = 'none',
  VERIFIED = 'verified',
  UNVERIFIED = 'unverified',
  FILE = 'file',
}

export function licenseStatusIsActive(licenseStatus: LicenseStatus): boolean {
  return licenseStatus === LicenseStatus.LicenseActivated || licenseStatus === LicenseStatus.LicenseEvaluation;
}

export type LicenseState = {
  daysLeft: number;
  expiration: number;
  hasKey: boolean;
  hasTrial: boolean;
  initialized: boolean;
  licensee: string;
  licenseEngine: string;
  licenseFile: string;
  licenseKey: string;
  licenseScope: string;
  result: number;
  status: LicenseStatus;
  trialType?: LicenseTrialType; // only exists for trial
  ts: number;
};

export function getLicenseStateAsMessage(licenseState: LicenseState, includeNonAlert?: boolean): string {
  const daysLeft = licenseState.daysLeft as number;
  if (licenseState.status === LicenseStatus.LicenseEvaluation) {
    if (isNearToExpiration(daysLeft) || includeNonAlert) {
      return i18next.t('licenseDialog.licenseEvaluationEndsInText', { count: daysLeft });
    }
  } else if (licenseState.status === LicenseStatus.LicenseActivated) {
    if (isNearToExpiration(daysLeft) || includeNonAlert) {
      return i18next.t('licenseDialog.licenseWillExpireInText', { count: daysLeft });
    }
  } else if (licenseState.status === LicenseStatus.LicenseExpired) {
    const expiration = licenseState.expiration as number;
    if (isWithinGracePeriod(daysLeft, expiration)) {
      return i18next.t('licenseDialog.licenseExpiredGracePeriodText');
    } else {
      return i18next.t('licenseDialog.licenseExpiredText');
    }
  } else {
    logger().logError('License status unknown. Could not construct license state message.');
  }
  return '';
}

export function licenseStateFromJsonString(jsonString: string): LicenseState {
  return JSON.parse(jsonString, function (this: LicenseState, key, value) {
    // This reviver function renames keys containing dashes (-), so that
    // accessing them from the object is easier.
    if (key === 'product-key') {
      this.licenseKey = value; // Effectively renames the property key
      return; // Removes the original property
    } else if (key === 'has-key') {
      this.hasKey = value;
      return;
    } else if (key === 'has-trial') {
      this.hasTrial = value;
      return;
    } else if (key === 'license-file') {
      this.licenseFile = value;
      return;
    } else if (key === 'days-left') {
      this.daysLeft = value;
      return;
    } else if (key === 'license-engine') {
      this.licenseEngine = value;
      return;
    } else if (key === 'license-scope') {
      this.licenseScope = value;
      return;
    } else if (key === 'trial-type') {
      this.trialType = value.toLowerCase();
      return;
    }
    return value; // Keeps the original property key
  });
}
