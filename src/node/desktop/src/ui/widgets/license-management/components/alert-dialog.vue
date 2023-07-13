<!--
 * alert-dialog.vue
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
import { useEventListener } from '@vueuse/core';
import { addApplicableDefaultOptions, DialogMessageOptions, DialogType } from './dialog-utils';
import { t } from 'i18next';

const SUPPORT_EMAIL = 'support@posit.co';

export default {
  props: {
    options: {
      type: Object,
      default: {
        type: DialogType.INFO,
        message: ''
      }
    },
    supportMessage: {
      type: String,
      default: t('alertDialog.supportMessage', { email: SUPPORT_EMAIL })
    },
  },
  data() {
    return {
      dialogOptions: addApplicableDefaultOptions(this.options as DialogMessageOptions),
    }
  },
  mounted() {
    useEventListener(document, 'keyup', this.onMaybeEscKeyUp);
    this.setInitialFocus();
  },
  methods: {
    onMaybeEscKeyUp(event: KeyboardEvent) {
      if (event.key === 'Escape') this.$emit('cancel');
    },
    setInitialFocus() {
      const defaultButton = this.useCancelAsDefaultButton ? this.$refs.cancelDialogButton : this.$refs.confirmDialogButton;
      (defaultButton as HTMLButtonElement).focus();
    },
  },
  computed: {
    useCancelAsDefaultButton() {
      return this.dialogOptions.useCancelAsDefaultButton === true;
    },
    dialogTypeIsError() {
      return this.dialogOptions.type === DialogType.ERROR;
    }
  },
  emits: ['cancel', 'confirm']
}
</script>

<template>
  <div class="dialog-screen" id="alertdialog-screen"></div>
  <div
    class="dialog-container alert-dialog-container"
    id="alertdialog-container"
    role="alertdialog"
    aria-modal="true"
    aria-labelledby="alertdialog-header"
    aria-describedby="alertdialog-message"
  >
    <div class="dialog-header" id="alertdialog-header">{{ dialogOptions.title }}</div>
    <div :class="'dialog-content alert-dialog-content' + (dialogTypeIsError ? '' : ' alert-short-height')" id="alertdialog-content">
      <img class="dialog-icon" id="alertdialog-icon" :src="dialogOptions.iconSrc" :alt="dialogOptions.iconAlt">
      <p
        class="dialog-message"
        id="alertdialog-message"
        >{{ dialogOptions.message }}<span
          v-if="dialogTypeIsError"><br><br><span v-html="supportMessage"
          ></span></span>
      </p>
    </div>
    <div class="dialog-footer" id="alertdialog-footer">
      <button
        v-if="dialogOptions.cancelButton && dialogOptions.cancelButton.length > 0"
        @click="$emit('cancel')"
        :aria-label="dialogOptions.cancelButton"
        ref="cancelDialogButton"
        id="alertdialog-cancel-button"
        :class="useCancelAsDefaultButton ? 'default-button' : ''"
        >{{ dialogOptions.cancelButton }}
      </button>
      <button
        v-if="dialogOptions.confirmButton && dialogOptions.confirmButton.length > 0"
        @click="$emit('confirm')"
        :aria-label="dialogOptions.confirmButton"
        ref="confirmDialogButton"
        id="alertdialog-confirm-button"
        :class="!useCancelAsDefaultButton ? 'default-button' : ''"
        >{{ dialogOptions.confirmButton }}
      </button>
    </div>
  </div>
</template>

<style scoped>
  .dialog-icon {
    height: 80px;
  }
  .dialog-message {
    white-space: pre-wrap;
  }
  .alert-dialog-container {
    width: 380px;
    padding: 12px;
    position: fixed;
    top: 40%;
    left: 40%;
    transform: translate(-40%, -40%);
    border-radius: 4px;
    background-color: white;
  }
  .alert-dialog-content {
    margin-top: 12px;
    padding: 8px;
    max-height: 150px;
    display: grid;
    grid-template-columns: 80px auto;
    align-items: center;
    column-gap: 8px;
  }

  .alert-short-height {
    height: 100px;
  }
</style>
