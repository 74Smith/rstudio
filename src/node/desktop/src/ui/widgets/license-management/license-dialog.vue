<script lang="ts">
import { licenseState } from './load';
import { useFileDialog } from '@vueuse/core';
import { logString } from '../../renderer-logging';
// import { useIpcRenderer } from '@vueuse/electron';

const { files, open } = useFileDialog({multiple: false, accept: '.lic'});
// const ipcRenderer = useIpcRenderer();

export default {
  data() {
    return {
      licenseState: { statusOutput: '' },
      files: files,
    };
  },
  mounted() {
    this.licenseState = licenseState;
    this.getLicenseStatus();
  },
  methods: {
    closeWindow() {
      logString('debug', 'closing window');
      window.close();
    },
    browse() {
      open();
    },
    getLicenseStatus() {
      (window as any).callbacks.getLicenseStatus()
        .then((response: string) => { this.licenseState.statusOutput = response });
    },
  }
}
</script>

<template>
  <div>
    <button type="button" @click="browse()">Select license file...</button>
  </div>
  <template v-if="files">
    <p>You have selected: <b>{{ files.length }} files</b></p>
    <li v-for="file of files" :key="file.name">
      {{ file.path }}
    </li>
  </template>
  <div>
    License status: {{ licenseState.statusOutput }}
    <button @click="getLicenseStatus()">Refresh License</button>
  </div>
  <div>
    <button @click="closeWindow()">Close</button>
  </div>
</template>