<!--
 * file-select-dialog.vue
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
import { useEventListener, useFileDialog } from '@vueuse/core';
import i18next from 'i18next';
import { nextTick } from 'process';

export default {
  props: {
    title: String,
    filePathLabel: String,
    // see https://developer.mozilla.org/en-US/docs/Web/HTML/Attributes/accept
    accept: {
      type: String,
      default: '*'
    },
    buttonBrowse: {
      type: String,
      default: i18next.t('common.buttonBrowse')
    },
    buttonConfirm: {
      type: String,
      default: i18next.t('common.buttonOk')
    },
    buttonCancel: {
      type: String,
      default: i18next.t('common.buttonCancel')
    },
    noFileSelected: {
      type: String,
      default: i18next.t('common.noFileSelected')
    },
  },
  data() {
    const { open, onChange } = useFileDialog({ multiple: false, accept: this.accept });
    return {
      selectedFilePath: '',
      openFileDialog: open,
      onFileDialogChange: onChange,
    }
  },
  mounted() {
    useEventListener(document, 'keyup', this.onMaybeEscKeyUp);
    this.setInitialFocus();
    this.onFileDialogChange((files) => this.updateSelectedFilePath(files));
  },
  methods: {
    onMaybeEscKeyUp(event: KeyboardEvent) {
      if (event.key === 'Escape') this.$emit('cancel');
    },
    setInitialFocus() {
      (this.$refs.browseButton as HTMLButtonElement).focus();
    },
    submitPath() {
      this.$emit('confirm', this.selectedFilePath);
    },
    updateSelectedFilePath(files: FileList | null) {
      if (files && files[0]) {
        this.selectedFilePath = (window as any).api.getFilePath(files[0]);
        return;
      }
      else {
        this.selectedFilePath = '';
      }

      nextTick(() => {
        if (this.isPathProvided) {
          (this.$refs.confirmDialogButton as HTMLButtonElement).focus();
        }
      });
    }
  },
  computed: {
    isPathProvided() {
      return this.selectedFilePath.length > 0;
    }
  },
  emits: ['cancel', 'confirm']
}
</script>

<template>
  <div class="dialog-screen" id="file-select-dialog-screen"></div>
  <div
    class="dialog-container file-select-dialog-container"
    id="file-select-dialog-container"
    role="dialog"
    aria-modal="true"
    aria-labelledby="file-select-dialog-header"
    aria-describedby="file-select-dialog-message"
  >
    <div class="dialog-header" id="file-select-dialog-header">{{ title }}</div>
    <div class="dialog-content file-select-dialog-content" id="file-select-dialog-content">
      <input
        type="text"
        class="file-text-input"
        id="file-text-input"
        name="file-text-input"
        v-model="selectedFilePath"
        :placeholder="noFileSelected"
        :aria-label="filePathLabel"
        required="true"
      >
      <button
        @click="openFileDialog()"
        ref="browseButton"
        id="file-select-dialog-browse-button"
        :aria-label="buttonBrowse"
        :class="!isPathProvided ? 'default-button' : ''"
        >{{ buttonBrowse }}
      </button>
    </div>
    <div class="dialog-footer" id="file-select-dialog-footer">
      <button
        @click="$emit('cancel')"
        ref="cancelDialogButton"
        id="file-select-dialog-cancel-button"
        :aria-label="buttonCancel"
        >{{ buttonCancel }}
      </button>
      <button
        @click="submitPath"
        ref="confirmDialogButton"
        id="file-select-dialog-confirm-button"
        :aria-label="buttonConfirm"
        :disabled="!isPathProvided"
        :aria-disabled="!isPathProvided"
        :class="isPathProvided ? 'default-button' : 'disabled-button'"
        >{{ buttonConfirm }}
      </button>
    </div>
  </div>
</template>

<style scoped>
  .file-select-dialog-container {
    width: 380px;
    padding: 12px;
    position: fixed;
    top: 40%;
    left: 40%;
    transform: translate(-40%, -40%);
    border-radius: 4px;
    background-color: white;
  }
  .file-select-dialog-content {
    margin-top: 12px;
    padding: 8px;
    height: 25px;
    display: grid;
    grid-template-columns: 75% 25%;
  }
  .file-text-input {
    max-width: 95%;
  }
</style>
