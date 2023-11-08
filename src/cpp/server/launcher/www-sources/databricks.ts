/*
 * databricks.ts
 *
 * Copyright (C) 2023 by Posit Software, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

/// <reference path="model.ts" />

class DatabricksInstanceControl {

   constructor(instances: DatabricksInstance[],
               readonly defaultInstance: string | null) {
      this.instances = instances;
   }

   onChangeUrl = (_authenticated: boolean, _url: string | null) => {}

   make(options: LauncherUIOptions): HTMLElement {
      let control = new LabeledFormControl(options, 'Databricks Workspace');
      let select = <HTMLSelectElement> document.createElement('select');
      select.className = options.select_class;
      select.id = control.controlId;

      let urls: string[] = this.instances.map(i => i.url);
      urls.push('None'); // Always give users an escape hatch.

      for (let url of urls) {
         let option = <HTMLOptionElement> document.createElement('option');
         option.value = url;
         option.text = url;
         if (this.defaultInstance === url) {
            option.selected = true;
         }
         select.add(option);
      }

      let button = <HTMLButtonElement> document.createElement('button');
      button.className = 'btn btn-primary';
      button.textContent = 'Sign In';
      button.onclick = (e: MouseEvent) => {
         e.preventDefault();
         this.setError(null);
         button.disabled = true;
         button.textContent = 'Signing In...';
         this.onTriggerSignIn().catch((e) => {
             button.disabled = false;
             button.textContent = 'Retry';
             this.setError(e);
         });
      };
      this.button = button;

      let span = <HTMLSpanElement> document.createElement('span');
      span.className = 'input-group-text';
      span.textContent = 'Signed In';
      this.span = span;

      let error = <HTMLParagraphElement> document.createElement('small');
      error.className = 'input-error';
      this.error = error;
      this.setError(null);

      select.addEventListener('change', () => {
         this.updateUrl(this.url());
      });
      this.select = select;
      this.updateUrl(this.url());

      let append = document.createElement('div');
      append.className = "input-group-append";
      append.appendChild(this.span);
      append.appendChild(this.button);

      let errorAppend = document.createElement('div');
      errorAppend.className = "col-12 error-group-append";
      errorAppend.appendChild(this.error);

      let host = document.createElement('div');
      host.className = "col-sm-6 input-group";
      host.appendChild(this.select);
      host.appendChild(append);
      host.appendChild(errorAppend);

      control.addControl(host);
      return control.host;
   }

   isNone(): boolean {
      return this.select?.value === 'None' ?? false;
   }

   url(): string | null {
      if (this.isNone()) {
         return null;
      }
      return this.select?.value
   }

   private async onTriggerSignIn() {
      let url = this.url();
      if (!url) {
         return;
      }
      let instance = this.instances.find(x => x.url === url);
      if (instance === undefined || !instance.oauth_client) {
         // This should never happen.
         return;
      }

      // Trigger the OAuth-based sign-in flow.
      await instance.oauth_client.startAuthCodeFlow();

      // If sign-in is successful, mark the corresponding instance as
      // authenticated now.
      for (let i = 0; i < this.instances.length; i++) {
         if (this.instances[i].url !== url) {
            continue;
         }
         this.instances[i].authenticated = true;
         break;
      }
      this.updateUrl(url);
   }

   isAuthenticated(url = this.url()): boolean {
      if (url === null) { return true; }

      const instance = this.instances.find(instance => instance.url === url);
      if (!instance) { return false; }

      return instance.authenticated;
   }

   private updateUrl(url: string | null): void {
      if (url === null) {
         this.button.style.display = 'none';
         this.button.ariaHidden = 'true';
         this.span.style.display = 'none';
         this.span.ariaHidden = 'true';

         // consider this the "none" selection and always set to true
         this.onChangeUrl(false, url)

         return;
      }
      for (const instance of this.instances) {
         if (instance.url !== url) {
            continue;
         }
         // show the "signed in" text and hide the button if already authed
         this.button.disabled = instance.authenticated || !instance.oauth_client;
         this.button.textContent = 'Sign In';
         this.button.style.display = instance.authenticated ? 'none' : '';
         this.button.ariaHidden = instance.authenticated ? 'true' : 'false';

         this.span.style.display = instance.authenticated ? '' : 'none';
         this.span.ariaHidden = instance.authenticated ? 'false' : 'true';
        
         this.onChangeUrl(instance.authenticated, url)
             
         break;
      }
   }

   private setError(err: Error | null): void {
      this.error.style.display = err ? '' : 'none';
      this.error.ariaHidden = err ? 'false' : 'true';
      this.error.textContent = err ? err.message : '';
   }

   private instances: DatabricksInstance[];
   private select: HTMLSelectElement = null;
   private button: HTMLButtonElement = null;
   private span: HTMLElement = null;
   private error: HTMLElement = null;
}
