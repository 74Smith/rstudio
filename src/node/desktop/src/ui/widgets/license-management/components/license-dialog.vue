<!--
 * license-dialog.vue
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
import { initI18n } from '../../../../main/i18n-manager';
import { t } from 'i18next';
import { nextTick, watch } from 'vue';


initI18n();

enum ActiveButton {
  NONE,
  SELECT_LICENSE,
  REMOVE_LICENSE
}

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
    removeLicenseText: {
      type: String,
      default: t('licenseDialog.removeLicense')
    },
    removeLicenseConfirmationText: {
      type: String,
      default: t('licenseDialog.removeLicenseConfirmationText')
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
    },
    statusDescription: String,
    stateMessage: String,
    status: String,
    licenseKey: String,
    licensee: String,
    interactionEnabled: Boolean
  },
  data() {
    return {
      activeTab: this.licenseTabTitle,
      activeButtonRef: ActiveButton.NONE
    };
  },
  mounted() {
    useEventListener(document, 'keyup', this.onMaybeEscKeyUp);
    this.setInitialFocus();
    watch(() => this.interactionEnabled, this.setFocusToLastActiveButton)
  },
  methods: {
    onMaybeEscKeyUp(event: KeyboardEvent) {
      if (this.interactionEnabled && event.key === 'Escape') this.$emit('close');
    },
    setInitialFocus() {
      if (this.interactionEnabled) {
        (this.$refs.closeDialogButton as HTMLButtonElement).focus();
      }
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
      return this.interactionEnabled && (this.activeTab === tab);
    },
    switchTabs() {
      this.setActiveTab(this.isActiveTab(this.licenseTabTitle) ? this.diagnosticsTabTitle : this.licenseTabTitle);
    },
    selectLicense() {
      this.activeButtonRef = ActiveButton.SELECT_LICENSE;
      this.$emit('select-license');
    },
    removeLicense() {
      this.activeButtonRef = ActiveButton.REMOVE_LICENSE;
      this.$emit('remove-license');
    },
    // This will focus on the button that activated the modal which was
    // just closed.
    setFocusToLastActiveButton() {
      if (this.interactionEnabled) {
        nextTick(() => {
          switch (this.activeButtonRef) {
          case ActiveButton.SELECT_LICENSE:
            (this.$refs.selectLicenseButton as HTMLButtonElement).focus();
            break;
          case ActiveButton.REMOVE_LICENSE:
            (this.$refs.removeLicenseButton as HTMLButtonElement).focus();
            break;
          default:
            break;
        }
        this.activeButtonRef = ActiveButton.NONE;
        })
      }
    }
  },
  computed: {
    licenseIsActivated() {
      return this.status === 'activated';
    },
    licenseIsExpired() {
      return this.status === 'expired';
    },
  },
  emits: ['close', 'remove-license', 'select-license']
}
</script>

<template>
  <div
    class="dialog-container"
    :class="interactionEnabled ? '' : 'pointer-interaction-disabled'"
    id="license-dialog-container"
    role="dialog"
    aria-modal="true"
    aria-labelledby="license-dialog-header"
    aria-describedby="license-dialog-license-state"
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
        :class="'tab-left' + (isActiveTab(licenseTabTitle) ? ' active-tab' : '')"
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
        :class="'tab-right' + (isActiveTab(diagnosticsTabTitle) ? ' active-tab' : '')"
        id="license-dialog-diagnostics-button"
        ref="diagnosticsTabButton"
        >{{ diagnosticsTabTitle }}
      </button>
    </div>
    <div class="dialog-content" id="license-dialog-content">
      <div role="tabpanel" id="license-tab-panel" v-if="isActiveTab(licenseTabTitle)" aria-labelledby="license-dialog-license-button">
        <div class="license-state" id="license-dialog-license-state">
          {{ stateMessage }}
        </div>
        <div v-if="licenseIsActivated" class="license-info" id="license-dialog-license-info">
          <table role="presentation" style="width: 100%; border-spacing: 0 4px;">
            <colgroup>
              <col span="1" style="width: 25%;">
              <col span="1" style="width: 75%;">
            </colgroup>
            <tbody>
              <tr>
                <td><label for="license-key">{{ licenseKeyLabel }}</label></td>
                <td><input :value="licenseKey" type="text" id="license-key" readonly></td>
              </tr>
              <tr>
                <td><label for="licensee">{{ licenseeLabel }}</label></td>
                <td><input :value="licensee" type="text" id="licensee" readonly></td>
              </tr>
            </tbody>
          </table>
        </div>
        <div class="dialog-actions" id="license-dialog-actions">
          <button
            @click="selectLicense"
            id="license-dialog-select-file-button"
            ref="selectLicenseButton"
            >{{ licenseIsActivated ? selectNewLicenseFile : selectLicenseFile }}
          </button>
          <button
            v-if="licenseIsActivated"
            @click="removeLicense"
            id="license-dialog-remove-license-button"
            ref="removeLicenseButton"
            >{{ removeLicenseText }}
          </button>
        </div>
        <div v-if="!licenseIsActivated" class="license-how-to-get">
          <a href="https://www.rstudio.org/links/get_pro_desktop" target="_blank">{{ howToGetALicense }}</a>
        </div>
      </div>
      <div role="tabpanel" id="diagnostics-tab-panel" v-if="isActiveTab(diagnosticsTabTitle)" aria-labelledby="license-dialog-diagnostics-button">
        <div class="diagnostics-content" :tabindex="isActiveTab(diagnosticsTabTitle) ? 0 : -1">
          <pre
            id="license-dialog-license-status-description"
            aria-label="License Diagnostics Status Description"
            >{{ statusDescription }}</pre>
        </div>
      </div>
    </div>
    <div class="dialog-footer" id="license-dialog-footer">
      <button
        :tabindex="interactionEnabled ? 0 : -1"
        @click="$emit('close')"
        :aria-label="licenseIsExpired ? buttonQuit : buttonOk"
        class="default-button"
        ref="closeDialogButton"
        >{{ licenseIsExpired ? buttonQuit : buttonOk }}
      </button>
    </div>
  </div>
</template>

<style scoped>
  .active-tab {
    color: white;
    background: rgb(111, 107, 107);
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
  .pointer-interaction-disabled {
    pointer-events: none;
  }
  .tab-left {
    border-top-right-radius: 0;
    border-bottom-right-radius: 0;
    border-right: none;
  }
  .tab-right {
    border-top-left-radius: 0;
    border-bottom-left-radius: 0;
    border-left: none;
  }
</style>
