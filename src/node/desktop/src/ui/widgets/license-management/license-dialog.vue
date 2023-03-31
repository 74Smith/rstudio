<script lang="ts">
import { licenseState } from './load';
import { useFileDialog } from '@vueuse/core';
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
  async mounted() {
    this.licenseState = licenseState;
    this.getLicenseData();
  },
  methods: {
    // showDevTools() {
    //   (window as any).callbacks.showDevTools();
    // },
    closeWindow() {
      logString('debug', 'closing window');
      window.close();
    },
    browse() {
      open();
    },
    doRemoveLicense() {
      // TODO: implement
      window.alert('TODO');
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
      this.activeTab = tab;
    },
    isActiveTab(tab: string) {
      return this.activeTab === tab;
    },
    licenseIsActivated() {
      return this.licenseState.status === 'activated';
    },
    licenseIsExpired() {
      return this.licenseState.status === 'expired';
    }
  }
}
</script>

<template>
  <div class="modal-header">{{ dialogTitle }}</div>
  <div class="dialog-tabs">
    <button @click="setActiveTab(licenseTabTitle)">{{ licenseTabTitle }}</button>
    <button @click="setActiveTab(diagnosticsTabTitle)">{{ diagnosticsTabTitle }}</button>
  </div>
  <div class="dialog-content">
    <div v-if="isActiveTab(licenseTabTitle)">
      <div>
        {{ licenseState.stateMessage }}
      </div>
      <div v-if="licenseIsActivated()">
        <div>
          <label for="license-key">{{ licenseKeyLabel }}</label>
          <input v-model="licenseState.licenseKey" type="text" id="license-key" readonly>
        </div>
        <div>
          <label for="licensee">{{ licenseeLabel }}</label>
          <input v-model="licenseState.licensee" type="text" id="licensee" readonly>
        </div>
      </div>
      <div>
        <button @click="browse()">{{ licenseIsActivated() ? selectNewLicenseFile : selectLicenseFile }}</button>
        <button v-if="licenseIsActivated()" @click="doRemoveLicense()">{{ removeLicense }}</button>
      </div>
      <div v-if="!licenseIsActivated()">
        <div>
          <a href="https://posit.co/products/open-source/rstudio/">{{ howToGetALicense }}</a>
        </div>
      </div>
      <!-- <template v-if="files">
        <p>You have selected: <b>{{ files.length }} files</b></p>
        <li v-for="file of files" :key="file.name">
          {{ file.path }}
        </li>
      </template> -->
      <!-- <button id="refresh-license-button" @click="getLicenseStatusDescription()">Refresh License</button> -->
    </div>
    <div v-if="isActiveTab(diagnosticsTabTitle)">
      <div class="licenseStatusDiv">
        <pre>{{ licenseState.statusDescription }}</pre>
      </div>
    </div>
    <!-- <div>
      <button @click="showDevTools()">Dev Tools</button>
    </div> -->
  </div>
  <div class="modal-footer">
    <button @click="closeWindow()">{{ licenseIsExpired() ? buttonQuit : buttonOk }}</button>
  </div>
</template>

<style>
  .modal-header {
    text-align: center;
    margin-bottom: 10px;
    padding: 5px 0;
  }
  .modal-footer {
    text-align: right;
    margin-top: 10px;
    padding: 5px 0;
    float: bottom;
  }
  .dialog-tabs {
    text-align: center;
    margin: 10px 0;
  }
  .dialog-content {
    padding: 10px;
    outline: 1px solid;
    outline-color: black;
    border-radius: 4px;
    background-color: grey;
    height: 220px;
  }
  .licenseStatusDiv {
    margin: 0 2px;
    max-height: 220px;
    overflow: auto;
    padding: 0 10px;
    color: white;
    background-color: black;
  }
  input {
    width: 70%;
  }
</style>
