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
   constructor(readonly instances: DatabricksInstance[],
               readonly defaultInstance: string | null) {
   }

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

      this.select = select;

      let host = document.createElement('div');
      host.className = "col-sm-6 input-group";
      host.appendChild(this.select);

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

   private select: HTMLSelectElement = null;
}
