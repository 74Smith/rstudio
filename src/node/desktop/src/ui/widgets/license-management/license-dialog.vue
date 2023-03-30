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
    buttonOk: {
      type: String,
      default: t('common.buttonOk')
    },
  },
  data() {
    return {
      licenseState: {
        statusOutput: '',
        stateOutput: ''
      },
      files: files,
      activeTab: this.licenseTabTitle,
    };
  },
  async mounted() {
    this.licenseState = licenseState;
    this.getLicenseStatus();
    this.getCurrentLicenseState();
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
    getLicenseStatus() {
      (window as any).desktopBridge.getLicenseStatusMessage((licenseStatus: string) => {
        this.licenseState.statusOutput = licenseStatus;
      });
    },
    getCurrentLicenseState() {
      (window as any).desktopBridge.getCurrentLicenseStateMessage((currentLicenseState: string) => {
        this.licenseState.stateOutput = currentLicenseState;
      });
    },
    setActiveTab(tab: string) {
      this.activeTab = tab;
    },
    isActiveTab(tab: string) {
      return this.activeTab === tab;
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
        {{ licenseState.stateOutput }}
      </div>
      <div>
        <button @click="browse()">{{ selectLicenseFile }}</button>
      </div>
      <template v-if="files">
        <p>You have selected: <b>{{ files.length }} files</b></p>
        <li v-for="file of files" :key="file.name">
          {{ file.path }}
        </li>
      </template>
      <button id="refresh-license-button" @click="getLicenseStatus()">Refresh License</button>
    </div>
    <div v-if="isActiveTab(diagnosticsTabTitle)">
      <div class="licenseStatusDiv">
        <pre>{{ licenseState.statusOutput }}</pre>
      </div>
    </div>
    <!-- <div>
      <button @click="showDevTools()">Dev Tools</button>
    </div> -->
  </div>
  <div class="modal-footer">
    <button @click="closeWindow()">{{ buttonOk }}</button>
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
</style>
