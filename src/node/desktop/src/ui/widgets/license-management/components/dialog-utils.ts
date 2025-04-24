/*
 * dialog-utils.ts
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
 */

/* eslint-disable @typescript-eslint/no-explicit-any */

import i18next from 'i18next';
import { changeLanguage, initI18n as initI18next } from '../../../../main/i18n-manager';

export interface DialogMessageOptions {
  type: DialogType;
  message: string;
  title?: string;
  detail?: string;
  iconSrc?: string;
  iconAlt?: string;
  confirmButton?: string;
  cancelButton?: string;
  useCancelAsDefaultButton?: boolean;
}

export enum DialogType {
  QUESTION,
  INFO,
  WARNING,
  ERROR,
  PROGRESS,
}

export function addApplicableDefaultOptions(options: DialogMessageOptions): DialogMessageOptions {
  options.confirmButton = options.confirmButton ?? getConfirmButton(options.type);
  options.cancelButton = options.cancelButton ?? getCancelButton(options.type);
  options.useCancelAsDefaultButton = options.useCancelAsDefaultButton ?? false;
  options.iconSrc = options.iconSrc ?? getDefaultIconSrc(options.type);
  options.iconAlt = options.iconAlt ?? getDefaultIconAlt(options.type);
  return options;
}

export function initI18n(): void {
  initI18next();
  changeLanguage((window as any).licenseDialogCallbacks.getLanguage()).catch((err: any) =>
    (window as any).desktopLogger.logError(err),
  );
}

function getConfirmButton(dialogType: DialogType): string | undefined {
  switch (dialogType) {
    case DialogType.QUESTION:
      return i18next.t('common.buttonYes');
    case DialogType.INFO:
    case DialogType.WARNING:
    case DialogType.ERROR:
      return i18next.t('common.buttonOk');
    default:
      return undefined;
  }
}

function getCancelButton(dialogType: DialogType): string | undefined {
  switch (dialogType) {
    case DialogType.QUESTION:
      return i18next.t('common.buttonNo');
    case DialogType.PROGRESS:
      return i18next.t('common.buttonCancel');
    case DialogType.INFO:
    case DialogType.WARNING:
    case DialogType.ERROR:
    default:
      return undefined;
  }
}

function getDefaultIconSrc(dialogType: DialogType): string {
  let img = '';
  switch (dialogType) {
    case DialogType.QUESTION:
      img = 'dialog_question@2x.png';
      break;
    case DialogType.PROGRESS:
    case DialogType.INFO:
      img = 'dialog_info@2x.png';
      break;
    case DialogType.WARNING:
      img = 'dialog_warning@2x.png';
      break;
    case DialogType.ERROR:
      img = 'dialog_error@2x.png';
      break;
    default: {
      return '';
    }
  }

  // image location is based on webpack assets placement
  // see src/node/desktop/webpack.renderer.config.js
  // in packaged apps, we need to step up one directory level since the relative path
  // includes `license_management`, but the assets are not stored within this subdirectory
  const isPackaged = (window as any).appIsPackaged as boolean;
  return `${isPackaged ? '../' : ''}` + 'assets/img/' + img;
}

function getDefaultIconAlt(dialogType: DialogType): string {
  switch (dialogType) {
    case DialogType.QUESTION:
      return i18next.t('imgAlt.dialogQuestion');
    case DialogType.PROGRESS:
    case DialogType.INFO:
      return i18next.t('imgAlt.dialogInfo');
    case DialogType.WARNING:
      return i18next.t('imgAlt.dialogWarning');
    case DialogType.ERROR:
      return i18next.t('imgAlt.dialogError');
    default: {
      return '';
    }
  }
}
