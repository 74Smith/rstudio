import { createApp, defineAsyncComponent, reactive } from 'vue';
import LicenseDialog from './license-dialog.vue';

const app = createApp(defineAsyncComponent(async () => LicenseDialog)); //Increment);

app.config.unwrapInjectedRef = true;
app.mount('#app');

export const licenseState = reactive({
  statusOutput: 'unknown',
});
