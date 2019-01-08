/*
 * control.ts
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

abstract class LauncherControl {
   make(uiOptions: LauncherUIOptions): HTMLElement {
      let host = document.createElement('div');
      host.className = "form-group";

      // Create the label for the control 
      let label = document.createElement('label');
      label.className = "col-sm-3 control-label";
      label.innerText = this.label();

      // Allow word-breaking (labels are arbitrary and unbroken words can create very unslightly
      // layouts)
      label.style.wordWrap = "break-word";

      host.appendChild(label);

      // Create the host host for the control
      let col = document.createElement('div');
      col.className = "col-sm-6";
      let group = document.createElement('div');
      group.className = "input-group";

      col.appendChild(group);
      host.appendChild(col);

      // Ask the derived class to inject the created control
      this.create(col, group, uiOptions);

      return host;
   }

   abstract create(column: HTMLElement, group: HTMLElement, uiOptions: LauncherUIOptions): void;
   abstract label(): string;
}


