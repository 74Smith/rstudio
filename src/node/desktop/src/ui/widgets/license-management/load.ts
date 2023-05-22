/*
 * load.ts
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
 */

import { createApp } from 'vue';
import LicenseManagement from './license-management.vue';
import LicenseDialog from './components/license-dialog.vue';
import AlertDialog from './components/alert-dialog.vue';
import FileSelectDialog from './components/file-select-dialog.vue';

const app = createApp(LicenseManagement);
app.component('LicenseDialog', LicenseDialog);
app.component('AlertDialog', AlertDialog);
app.component('FileSelectDialog', FileSelectDialog);
app.config.unwrapInjectedRef = true;
app.mount('#app');
