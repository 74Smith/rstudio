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

   make(options: LauncherUIOptions): HTMLElement {
      const prettifyName = (p: string) => {
        return p.replace(/[-_]/g, " ").replace(/(^|\s)\S/g, (t: string) => t.toUpperCase());
      }
      let control = new LabeledFormControl(options, 'Databricks Workspace');
      let select = <HTMLSelectElement> document.createElement('select');
      select.className = options.select_class;
      select.id = control.controlId;

      for (let instance of this.instances) {
         let option = <HTMLOptionElement> document.createElement('option');
         option.value = instance.url;
         const instanceDisplayName = instance.display_name ?? prettifyName(instance.name);
         option.text = instanceDisplayName + ' (' + instance.url + ')'; 
         select.add(option);
      }

      let option = <HTMLOptionElement> document.createElement('option');
      option.value = 'None';
      option.text = 'None';
      select.add(option);
      if (this.defaultInstance !== null) {
         select.value = this.defaultInstance || 'None';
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
            button.textContent = "Retry";
            this.setError(e);
            // Trigger on change here so that the modal is resized to fit the
            // error message.
            this.onChange?.();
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
         this.setError(null);
         this.onChange?.();
         this.restyle(this.instance());
      });
      this.select = select;
      this.restyle(this.instance());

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
      return this.select?.value ? this.select.value === "None" : true;
   }

   instance(): DatabricksInstance | null {
      if (this.isNone()) {
         return null;
      }
      let instance = this.instances.find(x => x.url === this.select?.value);
      return instance === undefined ? null : instance;
   }

   private async onTriggerSignIn() {
      let instance = this.instance();
      if (!instance) {
         return;
      }

      // Trigger the OAuth-based sign-in flow.
      await instance.oauth_client.startAuthCodeFlow();

      // If sign-in is successful, mark the corresponding instance as
      // authenticated now.
      instance.authenticated = true;
      this.restyle(instance);
      this.onChange?.();
   }

   private restyle(instance: DatabricksInstance | null): void {
      if (instance === null) {
         this.button.style.display = 'none';
         this.button.ariaHidden = 'true';
         this.span.style.display = 'none';
         this.span.ariaHidden = 'true';
         return;
      }

      this.button.disabled = instance.authenticated || !instance.oauth_client;
      this.button.textContent = 'Sign In';
      this.button.style.display = instance.authenticated ? 'none' : '';
      this.button.ariaHidden = instance.authenticated ? 'true' : 'false';
      this.span.style.display = instance.authenticated ? '' : 'none';
      this.span.ariaHidden = instance.authenticated ? 'false' : 'true';
   }

   private setError(err: Error | null): void {
      this.error.style.display = err ? '' : 'none';
      this.error.ariaHidden = err ? 'false' : 'true';
      this.error.textContent = err ? err.message : '';
   }

   private instances: DatabricksInstance[];
   private button: HTMLButtonElement = null;
   private span: HTMLElement = null;
   private error: HTMLElement = null;
   private select: HTMLSelectElement = null;
   public onChange: () => void = null;
}
