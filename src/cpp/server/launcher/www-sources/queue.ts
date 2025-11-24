/*
 * queue.ts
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

/// <reference path="control.ts" />

class QueueControl extends LauncherControl {
   constructor(readonly queues: Array<string>,
               readonly defaultQueue = '') {
      super();
   }

   create(column: HTMLElement, group: HTMLElement): void {
      this.select = document.createElement('select');
      this.select.className = this.uiOptions.select_class;
      this.select.id = this.controlId;
      for (let val of this.queues) {
         let option = <HTMLOptionElement> document.createElement('option');
         option.value = val;
         option.text = val;
         if (val === this.defaultQueue) {
            option.selected = true;
            option.text += " (default)"; // Indicate the default, as with images.
            this.select.prepend(option);
         } else {
            this.select.appendChild(option);
         }
      }
      this.select.addEventListener("change", () => {
        this.onChange?.(this.select.value);
      })
      group.appendChild(this.select);
   }
   
   value(): string {
      return this.select.options[this.select.selectedIndex].value
   }

   set(value: string): void {
      for (let i = 0; i < this.select.options.length; i++) {
         if (this.select.options[i].value === value) {
            this.select.selectedIndex = i;
            this.onChange?.(value)
            break;
         }
      }

   }

   label(): string {
      return "Queue";
   }

   select: HTMLSelectElement;
}

