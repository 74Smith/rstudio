/*
 * snowflake.ts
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

class SnowflakeAccountControl {

   constructor(accounts: SnowflakeAccount[],
               readonly defaultAccount: string | null) {
      this.accounts = accounts;
   }

   make(options: LauncherUIOptions): HTMLElement {
      let control = new LabeledFormControl(options, 'Snowflake Account');
      let select = <HTMLSelectElement> document.createElement('select');
      select.className = options.select_class;
      select.id = control.controlId;

      for (let account of this.accounts) {
         let option = <HTMLOptionElement> document.createElement('option');
         option.value = account.accountId;
         option.text = account.display_name ?
            (account.display_name + ' (' + account.accountId + ')') :
            account.accountId;
         select.add(option);
      }

      let option = <HTMLOptionElement> document.createElement('option');
      option.value = 'None';
      option.text = 'None';
      select.add(option);
      if (this.defaultAccount !== null) {
         select.value = this.defaultAccount || 'None';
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
         this.restyle(this.account());
      });
      this.select = select;
      this.restyle(this.account());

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

   account(): SnowflakeAccount | null {
      if (this.isNone()) {
         return null;
      }
      let account = this.accounts.find(x => x.accountId === this.select?.value);
      return account === undefined ? null : account;
   }

   private async onTriggerSignIn() {
      let account = this.account();
      if (!account) {
         return;
      }

      // Trigger the OAuth-based sign-in flow.
      const scope = await account.oauth_client.startAuthCodeFlow();

      // The scope that comes in will be something like 'refresh_token
      // session:role:PUBLIC', from which we need to extract the role.
      let role = '';
      for (const s of scope.split(' ')) {
         if (s.startsWith('session:role:')) {
            role = s.replace('session:role:', '');
            break;
         }
      }

      // If sign-in is successful, mark the corresponding account as
      // authenticated now.
      account.authenticated = true;
      account.role = role;
      this.restyle(account);
      this.onChange?.();
   }

   private restyle(account: SnowflakeAccount | null): void {
      if (account === null) {
         this.button.style.display = 'none';
         this.button.ariaHidden = 'true';
         this.span.style.display = 'none';
         this.span.ariaHidden = 'true';
         return;
      }

      this.button.disabled = account.authenticated || !account.oauth_client;
      this.button.textContent = 'Sign In';
      this.button.style.display = account.authenticated ? 'none' : '';
      this.button.ariaHidden = account.authenticated ? 'true' : 'false';
      this.span.style.display = account.authenticated ? '' : 'none';
      this.span.ariaHidden = account.authenticated ? 'false' : 'true';
   }

   private setError(err: Error | null): void {
      this.error.style.display = err ? '' : 'none';
      this.error.ariaHidden = err ? 'false' : 'true';
      this.error.textContent = err ? err.message : '';
   }

   private accounts: SnowflakeAccount[];
   private button: HTMLButtonElement = null;
   private span: HTMLElement = null;
   private error: HTMLElement = null;
   private select: HTMLSelectElement = null;
   public onChange: () => void = null;
}
