import { createApp, defineAsyncComponent, reactive } from 'vue';
import LicenseDialog from './license-dialog.vue';

const app = createApp(defineAsyncComponent(async () => LicenseDialog));
app.config.unwrapInjectedRef = true;
app.mount('#app');

export const licenseState = reactive({
  statusDescription: 'unknown!',
  stateMessage: 'empty',
  status: '',
  licenseKey: '',
  licensee: '',
});
