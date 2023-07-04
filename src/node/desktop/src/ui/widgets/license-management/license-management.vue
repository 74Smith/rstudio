<!--
 * license-management.vue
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
-->


<script lang="ts">
import { t } from 'i18next';
import { nextTick } from 'vue';
import { DialogMessageOptions, DialogType, initI18n } from './components/dialog-utils';

initI18n();

enum LicenseAlertType {
  RemoveLicenseDisclaimer = 'REMOVE_LICENSE-DISCLAIMER',
  RemoveLicenseConfirmation = 'REMOVE_LICENSE-CONFIRMATION',
  RemoveLicenseCompleted = 'REMOVE_LICENSE-COMPLETED',
  ActivateLicenseCompleted = 'ACTIVATE_LICENSE-COMPLETED',
  Error = 'ERROR',
  Progress = 'PROGRESS',
  None = 'NONE'
}

export default {
  props: {
    removeLicenseDialogTitle: {
      type: String,
      default: t('licenseDialog.removeLicenseDialogTitle')
    },
    activateLicenseDialogTitle: {
      type: String,
      default: t('licenseDialog.activateLicenseDialogTitle')
    },
    selectLicenseDialogTitle: {
      type: String,
      default: t('licenseDialog.selectLicenseDialogTitle')
    },
    licenseFilePathLabel: {
      type: String,
      default: t('licenseDialog.licenseFilePathLabel')
    },
  },
  data() {
    return {
      licenseState: {
        statusDescription: '',
        stateMessage: '',
        status: '',
        licenseKey: '',
        licensee: '',
        allowProductUsage: false,
      },
      alertOptions: {
        [LicenseAlertType.RemoveLicenseDisclaimer]: {
          type: DialogType.QUESTION,
          title: this.removeLicenseDialogTitle,
          message: t('licenseDialog.removeLicenseDisclaimerMessage'),
          detail: t('licenseDialog.removeLicenseDisclaimerDetail'),
          useCancelAsDefaultButton: true,
        },
        [LicenseAlertType.RemoveLicenseConfirmation]: {
          type: DialogType.QUESTION,
          title: this.removeLicenseDialogTitle,
          message: t('licenseDialog.removeLicenseConfirmationMessage'),
          detail: t('licenseDialog.removeLicenseConfirmationDetail'),
          useCancelAsDefaultButton: true,
        },
        [LicenseAlertType.RemoveLicenseCompleted]: {
          type: DialogType.INFO,
          title: this.removeLicenseDialogTitle,
          message: t('licenseDialog.removeLicenseCompletedMessage'),
        },
        [LicenseAlertType.ActivateLicenseCompleted]: {
          type: DialogType.INFO,
          title: this.activateLicenseDialogTitle,
          message: t('licenseDialog.activateLicenseCompletedMessage'),
        },
        [LicenseAlertType.Error]: {
          type: DialogType.ERROR,
          title: '',
          message: t('common.unknownErrorOccurred')
        },
        [LicenseAlertType.Progress]: {
          type: DialogType.PROGRESS,
          title: '',
          message: t('common.workingOnIt'),
          useCancelAsDefaultButton: true
        },
        [LicenseAlertType.None]: undefined
      },
      showAlert: false,
      currentAlertType: LicenseAlertType.None,
      currentAlertOptions: {},
      showSelectFile: false,
    };
  },
  created() {
    this.getLicenseData();
  },
  methods: {
    // Retrieve license data
    getLicenseStatusDescription() {
      (window as any).desktopBridge.getLicenseStatusDescription((response: string) => {
        this.licenseState.statusDescription = response;
      });
    },
    getLicenseStateMessage() {
      (window as any).desktopBridge.getLicenseStateMessage((response: string) => {
        this.licenseState.stateMessage = response;
      });
    },
    getLicenseKey() {
      (window as any).desktopBridge.getLicenseKey((response: string) => {
        this.licenseState.licenseKey = response;
      });
    },
    getLicensee() {
      (window as any).desktopBridge.getLicensee((response: string) => {
        this.licenseState.licensee = response;
      });
    },
    getLicenseStatus() {
      (window as any).desktopBridge.getLicenseStatus((response: string) => {
        this.licenseState.status = response;
      });
    },
    allowProductUsage() {
      (window as any).desktopBridge.allowProductUsage((response: boolean) => {
        this.licenseState.allowProductUsage = response;
      });
    },
    getLicenseData() {
      this.getLicenseStatusDescription();
      this.getLicenseStateMessage();
      this.getLicenseStatus();
      this.getLicenseKey();
      this.getLicensee();
      this.allowProductUsage();
    },
    // License actions
    async removeLicense() {
      this.showProgressDialog(this.removeLicenseDialogTitle);
      (window as any).desktopBridge.removeLicense(async (message: string) => {
        this.closeCurrentAlert();
        if (message.length > 0) {
          // Replace the default error message with the result message
          const errorOptions = this.alertOptions[LicenseAlertType.Error];
          errorOptions.message = message;
          errorOptions.title = this.removeLicenseDialogTitle;
          this.showAlertDialog(LicenseAlertType.Error, errorOptions);
        } else {
          this.showAlertDialog(LicenseAlertType.RemoveLicenseCompleted);
        }
      });
    },
    removeLicenseAction() {
      this.showAlertDialog(LicenseAlertType.RemoveLicenseDisclaimer);
    },
    activateLicenseAction(filePath: string) {
      this.showSelectFile = false;
      this.showProgressDialog(this.activateLicenseDialogTitle);
      (window as any).desktopBridge.activateLicense(filePath, async (message: string) => {
        this.closeCurrentAlert();
        this.getLicenseData();
        if (message.length > 0) {
          // Replace the default error message with the result message
          const errorOptions = this.alertOptions[LicenseAlertType.Error];
          errorOptions.message = message;
          errorOptions.title = this.activateLicenseDialogTitle;
          this.showAlertDialog(LicenseAlertType.Error, errorOptions);
        } else {
          this.showAlertDialog(LicenseAlertType.ActivateLicenseCompleted);
        }
      });
    },
    closeLicenseManagement() {
      this.getLicenseData();
      nextTick(() => {
        (window as any).licenseDialogCallbacks.closeDialog({ shouldQuit: !this.licenseState.allowProductUsage });
        window.close();
      });
    },
    // Alert handling
    showAlertDialog(alertType?: LicenseAlertType, alertOptions?: DialogMessageOptions) {
      if (alertType) this.currentAlertType = alertType;
      if (alertOptions) this.currentAlertOptions = alertOptions;

      if (this.currentAlertType !== LicenseAlertType.None) {
        this.currentAlertOptions = this.alertOptions[this.currentAlertType];
        // wait until next tick so that the state change is picked up
        nextTick(() => this.showAlert = true);
      } else {
        this.getLicenseData();
      }
    },
    showProgressDialog(dialogTitle: string) {
      const progressOptions = this.alertOptions[LicenseAlertType.Progress];
      progressOptions.title = dialogTitle;
      this.showAlertDialog(LicenseAlertType.Progress, progressOptions);
    },
    closeCurrentAlert() {
      this.showAlert = false;
    },
    alertConfirm() {
      this.closeCurrentAlert();
      switch (this.currentAlertType) {
        case LicenseAlertType.RemoveLicenseDisclaimer:
          this.currentAlertType = LicenseAlertType.RemoveLicenseConfirmation;
          break;
        case LicenseAlertType.RemoveLicenseConfirmation:
          this.removeLicense();
          return;
        case LicenseAlertType.ActivateLicenseCompleted:
          this.closeLicenseManagement();
          return;
        case LicenseAlertType.RemoveLicenseCompleted:
        case LicenseAlertType.Error:
        default:
          this.currentAlertType = LicenseAlertType.None;
          break;
      }
      this.showAlertDialog();
    },
    alertCancel() {
      this.closeCurrentAlert();
      this.getLicenseData();
    },
  },
}
</script>

<template>
  <LicenseDialog
    :statusDescription="licenseState.statusDescription"
    :stateMessage="licenseState.stateMessage"
    :status="licenseState.status"
    :licenseKey="licenseState.licenseKey"
    :licensee="licenseState.licensee"
    :allowProductUsage="licenseState.allowProductUsage"
    :interactionEnabled="!showAlert && !showSelectFile"
    @close="closeLicenseManagement()"
    @remove-license="removeLicenseAction()"
    @select-license="showSelectFile = true"
  />
  <AlertDialog
    v-if="showAlert"
    :options="currentAlertOptions"
    @confirm="alertConfirm()"
    @cancel="alertCancel()"
  />
  <FileSelectDialog
    v-if="showSelectFile"
    :title="selectLicenseDialogTitle"
    :filePathLabel="licenseFilePathLabel"
    accept=".lic"
    @confirm="(filePath: string) => activateLicenseAction(filePath)"
    @cancel="showSelectFile = false;"
  />
</template>

<style>
  body {
    font-family: 'Lucida Grande', 'Lucida Sans Unicode', Helvetica, sans-serif;
    font-size: 10pt;
  }
  .dialog-container {
    margin: 16px 6px;
  }
  .dialog-header {
    text-align: center;
    vertical-align: middle;
    font-weight: bold;
  }
  .dialog-navigation {
    text-align: center;
    margin: 10px 0;
  }
  .dialog-content {
    padding: 20px;
    outline: 1px solid #c0c0c0;
    border-radius: 4px;
    background: #f3f4f4;
  }
  .dialog-actions {
    display: grid;
    grid-template-columns: 1fr max-content 1fr;
    gap: 4px;
  }
  .dialog-actions button {
    grid-column: 2 / 3;
    min-width: 188px;
    max-width: 370px;
    word-wrap: break-word;
    height: auto;
    min-height: 24px;
  }
  .dialog-footer {
    text-align: right;
    margin-top: 12px;
    float: bottom;
  }
  .dialog-footer button {
    margin-left: 8px;
  }
  .dialog-screen {
    position: fixed;
    top: 0;
    left: 0;
    width: 100%;
    height: 100%;
    background: black;
    opacity: 60%;
    pointer-events: none;
  }
  a {
    color: rgb(68, 112, 153);
  }
  input {
    width: 100%;
    border: none;
    outline: 1px solid #c0c0c0;
  }
  button {
    cursor: pointer;
    font-family: 'Lucida Grande', 'Lucida Sans Unicode', Helvetica, sans-serif;
    border: 1px solid #c0c0c0;
    border-radius: 4px;
    height: 24px;
    background-color: white;
    box-shadow: 0 1px 3px rgba(0,0,0,.1);
    padding: 0 1rem;
  }
  .default-button {
    color: white;
    background-color: rgb(50, 118, 181);
    border-color: rgb(50, 118, 181);
  }
  /**
   * :focus style is explicitly defined because if the
   * button triggering the opening of this dialog is clicked
   * (as opposed to keyboard selected), then the :focus-visible
   * styling is not applied. Only :focus styling is applied.
   */
  .default-button:focus {
    outline: 5px auto -webkit-focus-ring-color;
  }
  .disabled-button {
    cursor: default;
    background-color: #eeeeee;
  }
</style>
