/*
 * resource.ts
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
      }
      return description;
   }

   create(column: HTMLElement, group: HTMLElement): void {
      let units = this.resourceUnits(this.limit.type);

      // Add the control itself
      let input = document.createElement('input');
      input.type = "text";
      input.className = "form-control";
      if (typeof this.limit.defaultValue === "string") {
         // Show default value if supplied
         input.value = this.limit.defaultValue;
         input.placeholder = this.limit.defaultValue + " " + units;
      } else {
         input.placeholder = "Default";
      }
      group.appendChild(input);

      // Add the units if we have them
      if (units !== "") {
         let unitLabel = document.createElement('div');
         unitLabel.innerText = units;
         unitLabel.className = "input-group-addon";
         group.appendChild(unitLabel);
      }

      // Add an input hint
      let hint = document.createElement('small');
      column.appendChild(hint);

      // Create the limit
      this.input = new LimitInput(input, hint, this.limit, units);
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

   input: LimitInput;
}
