<script lang="ts">
import { licenseState } from './load';
import { useFileDialog } from '@vueuse/core';
import { logString } from '../../renderer-logging';

const { files, open } = useFileDialog({multiple: false, accept: '.lic'});

export default {
  data() {
    return {
      licenseState: { statusOutput: '' },
      files: files,
      activeTab: 'license',
    };
  },
  async mounted() {
    this.licenseState = licenseState;
    this.getLicenseStatus();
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
  <div class="modal-header">Manage RStudio License</div>
  <div class="dialog-tabs">
    <button @click="setActiveTab('license')">License</button>
    <button @click="setActiveTab('diagnostics')">Diagnostics</button>
  </div>
  <div class="dialog-content">
    <div v-if="isActiveTab('license')">
      <div>
        <button @click="browse()">Select license file...</button>
      </div>
      <template v-if="files">
        <p>You have selected: <b>{{ files.length }} files</b></p>
        <li v-for="file of files" :key="file.name">
          {{ file.path }}
        </li>
      </template>
      <button id="refresh-license-button" @click="getLicenseStatus()">Refresh License</button>
    </div>
    <div v-if="isActiveTab('diagnostics')">
      <div class="licenseStatusDiv">
        <pre>{{ licenseState.statusOutput }}</pre>
      </div>
    </div>
    <!-- <div>
      <button @click="showDevTools()">Dev Tools</button>
    </div> -->
  </div>
  <div class="modal-footer">
    <button @click="closeWindow()">OK</button>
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
    max-height: 230px;
    overflow: auto;
    padding: 0 10px;
    color: white;
    background-color: black;
  }
</style>
