<script lang="ts">
import { licenseState } from './load';
import { useEventListener, useFileDialog } from '@vueuse/core';
import { logString } from '../../renderer-logging';
import { initI18n } from '../../../main/i18n-manager';
import { t } from 'i18next';

const { files, open } = useFileDialog({multiple: false, accept: '.lic'});

initI18n();

export default {
  props: {
    dialogTitle: {
      type: String,
      default: t('licenseDialog.dialogTitle')
    },
    licenseTabTitle: {
      type: String,
      default: t('licenseDialog.licenseTabTitle')
    },
    diagnosticsTabTitle: {
      type: String,
      default: t('licenseDialog.diagnosticsTabTitle')
    },
    selectLicenseFile: {
      type: String,
      default: t('licenseDialog.selectLicenseFile')
    },
    selectNewLicenseFile: {
      type: String,
      default: t('licenseDialog.selectNewLicenseFile')
    },
    removeLicense: {
      type: String,
      default: t('licenseDialog.removeLicense')
    },
    howToGetALicense: {
      type: String,
      default: t('licenseDialog.howToGetALicense')
    },
    licenseKeyLabel: {
      type: String,
      default: t('licenseDialog.licenseKeyLabel')
    },
    licenseeLabel: {
      type: String,
      default: t('licenseDialog.licenseeLabel')
    },
    buttonOk: {
      type: String,
      default: t('common.buttonOk')
    },
    buttonQuit: {
      type: String,
      default: t('common.buttonQuit')
    }
  },
  data() {
    return {
      licenseState: {
        statusDescription: '',
        stateMessage: '',
        status: '',
        licenseKey: '',
        licensee: ''
      },
      files: files,
      activeTab: this.licenseTabTitle,
    };
  },
  mounted() {
    useEventListener(document, 'keyup', this.onMaybeEscKeyUp);
    this.setInitialFocus();
    this.licenseState = licenseState;
    this.getLicenseData();
  },
  methods: {
    // showDevTools() {
    //   (window as any).callbacks.showDevTools();
    // },
    onMaybeEscKeyUp(event: KeyboardEvent) {
      if (event.key === 'Escape') this.closeDialog();
    },
    setInitialFocus() {
      (this.$refs.closeDialogButton as HTMLButtonElement).focus();
    },
    closeDialog() {
      logString('debug', 'closing license dialog');
      if (this.licenseIsExpired()) {
        this.doQuitApplication();
        window.close();
      } else {
        window.close();
      }
    },
    browse() {
      open();
    },
    doRemoveLicense() {
      // TODO: implement
      window.alert('TODO: remove license');
    },
    doQuitApplication() {
      // TODO: quit the application
      window.alert('TODO: quit RStudio due to license expiry');
    },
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
    getLicenseData() {
      this.getLicenseStatusDescription();
      this.getLicenseStateMessage();
      this.getLicenseStatus();
      this.getLicenseKey();
      this.getLicensee();
    },
    setActiveTab(tab: string) {
      if (tab === this.licenseTabTitle) {
        (this.$refs.licenseTabButton as HTMLButtonElement).focus();
      } else {
        (this.$refs.diagnosticsTabButton as HTMLButtonElement).focus();
      }
      this.activeTab = tab;
    },
    isActiveTab(tab: string): boolean {
      return this.activeTab === tab;
    },
    switchTabs() {
      this.setActiveTab(this.isActiveTab(this.licenseTabTitle) ? this.diagnosticsTabTitle : this.licenseTabTitle);
    },
    licenseIsActivated(): boolean {
      return this.licenseState.status === 'activated';
    },
    licenseIsExpired(): boolean {
      return this.licenseState.status === 'expired';
    }
  }
}
</script>

<template>
  <div
    class="dialog-container"
    id="license-dialog-container"
    role="dialog"
    :title="dialogTitle"
    aria-modal="true"
    aria-labelledby="license-dialog-header"
  >
    <div class="dialog-header" id="license-dialog-header">{{ dialogTitle }}</div>
    <div
      class="dialog-navigation"
      role="tablist"
      id="license-dialog-navigation"
      aria-label="License Dialog Tabs"
      aria-orientation="horizontal"
      @keydown.left="switchTabs()"
      @keydown.right="switchTabs()"
      @keydown.home="setActiveTab(licenseTabTitle)"
      @keydown.end="setActiveTab(diagnosticsTabTitle)"
    >
      <button
        role="tab"
        :aria-selected="isActiveTab(licenseTabTitle)"
        :tabindex="isActiveTab(licenseTabTitle) ? 0 : -1"
        aria-controls="license-tab-panel"
        @click="setActiveTab(licenseTabTitle)"
        :class="isActiveTab(licenseTabTitle) ? 'active-tab' : ''"
        id="license-dialog-license-button"
        ref="licenseTabButton"
        >{{ licenseTabTitle }}
      </button>
      <button
        role="tab"
        :aria-selected="isActiveTab(diagnosticsTabTitle)"
        :tabindex="isActiveTab(diagnosticsTabTitle) ? 0 : -1"
        aria-controls="diagnostics-tab-panel"
        @click="setActiveTab(diagnosticsTabTitle)"
        :class="isActiveTab(diagnosticsTabTitle) ? 'active-tab' : ''"
        id="license-dialog-diagnostics-button"
        ref="diagnosticsTabButton"
        >{{ diagnosticsTabTitle }}
      </button>
    </div>
    <div class="dialog-content" id="license-dialog-content">
      <div role="tabpanel" id="license-tab-panel" v-if="isActiveTab(licenseTabTitle)" aria-labelledby="license-dialog-license-button">
        <div class="license-state" id="license-dialog-license-state">
          {{ licenseState.stateMessage }}
        </div>
        <div v-if="licenseIsActivated()" class="license-info" id="license-dialog-license-info">
          <table style="width: 100%;">
            <colgroup>
              <col span="1" style="width: 25%;">
              <col span="1" style="width: 75%;">
            </colgroup>
            <tbody>
              <tr>
                <td><label for="license-key">{{ licenseKeyLabel }}</label></td>
                <td><input v-model="licenseState.licenseKey" type="text" id="license-key" readonly></td>
              </tr>
              <tr>
                <td><label for="licensee">{{ licenseeLabel }}</label></td>
                <td><input v-model="licenseState.licensee" type="text" id="licensee" readonly></td>
              </tr>
            </tbody>
          </table>
        </div>
        <div class="dialog-actions" id="license-dialog-actions">
          <button
            @click="browse()"
            id="license-dialog-select-file-button"
            >{{ licenseIsActivated() ? selectNewLicenseFile : selectLicenseFile }}
          </button>
          <button
            v-if="licenseIsActivated()"
            @click="doRemoveLicense()"
            id="license-dialog-remove-license-button"
            >{{ removeLicense }}
          </button>
        </div>
        <div v-if="!licenseIsActivated()" class="license-how-to-get">
          <a href="https://posit.co/products/open-source/rstudio/" target="_blank">{{ howToGetALicense }}</a>
        </div>
        <!-- <template v-if="files">
            <p>You have selected: <b>{{ files.length }} files</b></p>
            <li v-for="file of files" :key="file.name">
              {{ file.path }}
            </li>
          </template> -->
        <!-- <button id="refresh-license-button" @click="getLicenseStatusDescription()">Refresh License</button> -->
      </div>
      <div role="tabpanel" id="diagnostics-tab-panel" v-if="isActiveTab(diagnosticsTabTitle)" aria-labelledby="license-dialog-diagnostics-button">
        <div class="diagnostics-content" :tabindex="isActiveTab(diagnosticsTabTitle) ? 0 : -1">
          <pre
            id="license-dialog-license-status-description"
            aria-label="License Diagnostics Status Description"
            >{{ licenseState.statusDescription }}</pre>
        </div>
      </div>
      <!-- <div>
          <button @click="showDevTools()">Dev Tools</button>
        </div> -->
    </div>
    <div class="dialog-footer" id="license-dialog-footer">
      <button
        @click="closeDialog()"
        aria-label="Close License Dialog"
        ref="closeDialogButton"
        >{{ licenseIsExpired() ? buttonQuit : buttonOk }}
      </button>
    </div>
  </div>
</template>

<style>
  .dialog-container {
    margin: 16px 6px;
    font-size: 10pt;
    font-family: 'Helvetica', 'Arial', sans-serif;
  }
  .dialog-header {
    text-align: center;
    vertical-align: middle;
    font-weight: bold;;
  }
  .dialog-navigation {
    text-align: center;
    margin: 10px 0;
  }
  .dialog-content {
    padding: 20px;
    outline: 1px solid;
    outline-color: black;
    border-radius: 4px;
    background-color: #e1e2e5;
    height: 200px;
  }
  .dialog-actions {
    display: flex;
    flex-direction: column;
    align-items: center;
    row-gap: 4px;
  }
  .dialog-footer {
    text-align: right;
    margin-top: 20px;
    float: bottom;
  }
  .active-tab {
    color: white;
    background: black;
  }
  .license-state {
    margin-top: 8px;
    margin-bottom: 30px;
  }
  .license-info {
    margin-top: 8px;
    margin-bottom: 30px;
  }
  .license-how-to-get {
    margin-top: 30px;
  }
  .diagnostics-content {
    font-size: medium;
    color: black;
    background-color: white;
    max-height: 200px;
    overflow: scroll;
    padding: 0 8px;
  }
  input {
    width: 100%;
  }
</style>
