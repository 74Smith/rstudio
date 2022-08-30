/*
 * resource.ts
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
/// <reference path="limit.ts" />

class ResourceControl extends LauncherControl {
   constructor(readonly limit: ResourceLimit) {
      super();
   }

   /**
    * Return the units associated with the given resource limit.
    * @param limitType The type of resource limit.
    */
   resourceUnits(limitType: string): string {
      let units = "";
      switch(limitType) {
         case "cpuCount":
            units = "CPUs";
            break;
         case "memory":
         case "memorySwap":
            units = "MB";
            break;
      }
      return units;
   }

   label(): string {
      let description = "";
      switch(this.limit.type) {
         case "cpuCount":
            description = "CPUs";
            break;
         case "cpuTime":
            description = "CPU Time";
            break;
         case "memory":
            description = "Memory";
            break;
         case "memorySwap":
            description = "Swap";
            break;
         default:
            // unknown type - must be plugin specific
            description = this.limit.type;
            break;
      }
      return description;
   }

   create(column: HTMLElement, group: HTMLElement): void {
      let units = this.resourceUnits(this.limit.type);

      // create optional table to hold input + units
      let controlParent: HTMLElement = group;
      let groupTable: HTMLTableElement;
      let groupTableRow: HTMLTableRowElement;
      if (this.uiOptions.table_layout) {
         groupTable = document.createElement('table');
         groupTable.setAttribute("role", "presentation");
         groupTable.style.setProperty("cellspacing", "0");
         groupTable.style.setProperty("cellpadding", "0");
         groupTable.createTFoot();
         groupTableRow = groupTable.createTBody().insertRow();
         controlParent = groupTableRow.insertCell();
      }

      // Add the control itself
      let input = document.createElement('input');
      input.type = "text";
      input.className = this.uiOptions.textbox_class;
      input.id = this.controlId;
      controlParent.appendChild(input);

      // Add the units if we have them
      if (units !== "") {
         if (this.uiOptions.table_layout) {
            controlParent = groupTableRow.insertCell();
         }
         let unitLabel = document.createElement('div');
         unitLabel.innerText = units;
         unitLabel.className = this.uiOptions.input_addon_class;
         controlParent.appendChild(unitLabel);
      }

      if (this.uiOptions.table_layout) {
         group.appendChild(groupTable);
      }

      // Add an input hint
      let hint = document.createElement('small');
      column.appendChild(hint);

      // Create the limit
      this.input = new LimitInput(input, hint, this.uiOptions, this.limit, units);
      input.addEventListener('blur', () => {
        if (!this.input.validateInput()) { return; }

        this.onChange?.(this.input.value());
      })
   }

   value(): ResourceLimit {
      if (this.input.value() === "") {
         return null;
      }
      return {
         type: this.limit.type,
         value: this.input.value()
      };
   }

   set(value: string): void {
      this.input.set(value);
   }

   input: LimitInput;
}
