/*
 * placement.ts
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


/// <reference path="model.ts" />
/// <reference path="control.ts" />

class PlacementControl extends LauncherControl {
   constructor(readonly name: string, 
               readonly values: Array<string>) {
      super();
   }

   label(): string {
      return this.name.slice(0, 1).toUpperCase() + this.name.slice(1);
   }

   create(column: HTMLElement, group: HTMLElement): void {
      if (this.values.length > 0) {
         // Constraint is a list; create a select box listing each constraint value
         let select = <HTMLSelectElement>document.createElement('select');
         select.className = this.uiOptions.select_class;
         select.id = this.controlId;
         let defaultVal = <HTMLOptionElement> document.createElement('option');
         defaultVal.value = "";    // Provide a default (empty) choice
         defaultVal.text = "Default";
         select.add(defaultVal);

         for (let val of this.values) {
            let option = <HTMLOptionElement> document.createElement('option');
            option.value = val;
            option.text = val;
            select.add(option);
         }

         select.addEventListener('change', () => {
           this.onChange?.(select.value);
         });

         this.select = select;
         group.appendChild(select);
      } else {
         // Constraint is free-form (no defined value); create a textbox instead
         this.input = <HTMLInputElement>document.createElement('input');
         this.input.type = "text";
         this.input.className = this.uiOptions.textbox_class;
         this.input.id = this.controlId;

         this.input.addEventListener('change', () => {
           this.onChange?.(this.input.value);
         });

         group.appendChild(this.input);
      }
   }

   constraint(): PlacementConstraint {
      let val = "";
      if (this.input !== null)
         val = this.input.value.trim();
      else if (this.select !== null)
         val = this.select.options[this.select.selectedIndex].value;
      if (val === "")
         return null;

      return {
         name: this.name,
         value: val
      };
   }

   set(value: string): void {
      if (this.input !== null) {
         // Text input: inject value directly
         this.input.value = value;
      } else if (this.select !== null) {
         // Select input: look for a matching value and select it
         for (let i = 0; i < this.select.options.length; i++) {
            if (this.select.options[i].value === value) {
               this.select.selectedIndex = i;
               break;
            }
         }
      }
   }

   enable(): void {
      if (this.input !== null) {
         this.input.disabled = false;
         return;
      }
      this.select.disabled = false;
   }

   disable(): void {
      if (this.input !== null) {
         this.input.disabled = true;
         return;
      }
      this.select.disabled = true;
   }

   select: HTMLSelectElement = null;
   input: HTMLInputElement = null;
}
