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
    }
  }
}
</script>

<template>
  <div>
    <button @click="browse()">Select license file...</button>
  </div>
  <template v-if="files">
    <p>You have selected: <b>{{ files.length }} files</b></p>
    <li v-for="file of files" :key="file.name">
      {{ file.path }}
    </li>
  </template>
  <div>
    License status: {{ licenseState.statusOutput }}
    <button id="refresh-license-button" @click="getLicenseStatus()">Refresh License</button>
  </div>
  <!-- <div>
    <button @click="showDevTools()">Dev Tools</button>
  </div> -->
  <div>
    <button @click="closeWindow()">Close</button>
  </div>
</template>