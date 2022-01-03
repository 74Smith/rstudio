/*
 * control.ts
 *
 * Copyright (C) 2022 by RStudio, PBC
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
   make(options: LauncherUIOptions): HTMLElement {
      this.uiOptions = options;
      this.formControl = new LabeledFormControl(options, this.label());
      this.controlId = this.formControl.controlId;

      // Create the host host for the control
      let col = document.createElement('div');
      col.className = "col-sm-6";
      let group = document.createElement('div');
      group.className = "input-group";

      col.appendChild(group);
      this.formControl.addControl(col);

      // Ask the derived class to inject the created control
      this.create(col, group);

      return this.formControl.host;
   }

   abstract create(column: HTMLElement, group: HTMLElement): void;
   abstract label(): string;
   private formControl: LabeledFormControl;
   protected uiOptions: LauncherUIOptions;
   protected controlId: string;
   public onChange?: (value: string) => void;
}


