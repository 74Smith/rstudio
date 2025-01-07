/*
 * limit.ts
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

class LimitInput {
   constructor(readonly input: HTMLInputElement, 
               readonly hint: HTMLElement,
               readonly uiOptions: LauncherUIOptions,
               readonly limit: ResourceLimit, 
               readonly units: string) {

      if (typeof this.limit.defaultValue === "string") {
         // Show default value if supplied
         this.input.value = this.formatNumber(this.limit.defaultValue);
         this.input.placeholder = this.formatNumber(this.limit.defaultValue) + " " + units;
      } else {
         this.input.placeholder = "Default";
      }

      // Validate when focus leaves the input element
      this.input.addEventListener("blur", () => {
         this.validateInput();
      });

      // Set initial value for hint
      this.clearHint();
   }

   formatNumber(num: string): string {
      let parsed = parseFloat(num);
      if (isNaN(parsed)) {
         return num;
      }
      // Launcher gives us limits in MB, so we need to convert them when
      // using GB for the UI.
      if (this.units === "GB") {
         parsed = parsed / 1024.0;
      }
      // Format with *up to* -- but hopefully fewer than -- two decimal places.
      return Number(parsed.toFixed(2)).toString();
   }

   clearHint(): void {
      // Reset the classes
      this.input.className = this.uiOptions.textbox_class;
      this.hint.className = this.uiOptions.input_hint_class;
      if (typeof this.limit.maxValue === "string" && this.limit.maxValue.length > 0) {
         // Show the maximum value as the hint if we know it
         this.hint.innerText = "Maximum " + this.formatNumber(this.limit.maxValue) + " " + this.units;
      } else {
         // If we don't have a max, hide the hint for now
         this.hint.style.display = "none";
      }
   }

   showError(error: string): void {
      this.input.className = this.uiOptions.textbox_error_class;
      this.hint.className = this.uiOptions.input_hint_error_class;
      this.hint.style.display = "";
      this.hint.innerText = error;
   }

   /**
    * Validate the input; returns true if it's valid, false otherwise. Has the side effect of
    * updating the validation UI.
    */
   validateInput(): boolean {

      // It's okay to enter nothing as that'll just result in default behavior
      let value = this.value();
      if (value === "") {
         this.clearHint();
         return true;
      }

      // First, make sure it's a number
      let num = parseFloat(value);
      if (isNaN(num)) {
         this.showError("Enter a number.");
         return false;
      }

      // negatives don't make any sense for any resource limit
      // zero doesn't make sense for most
      let allowZero = false;
      switch(this.limit.type) {
         case "cpuCount":
         case "cpuTime":
         case "memory":
         case "memorySwap":
            allowZero = false;
            break;
         default:
            // unknown type - must be plugin specific
            allowZero = true;
            break;
      }

      if (num < 0) {
         this.showError("Enter a positive number.");
         return false;
      }

      if (!allowZero && num == 0) {
         this.showError("Enter a number greater than 0.");
         return false;
      }

      // Validate the maximum value (but only if we have one)
      if (typeof this.limit.maxValue === "string") {
         let max = parseFloat(this.limit.maxValue);
         if (!isNaN(max) && num > max) {
            this.showError("Enter a maximum of " +
                           this.formatNumber(this.limit.maxValue) + " " +
                           this.units + ".");
            return false;
         }
      }

      this.clearHint();
      return true;
   }

   resourceLimit(): ResourceLimit {
      return this.limit;
   }

   value(): string {
      let value = this.input.value.trim();
      if (this.units !== "GB") {
         return value;
      }
      // We need to pass values to Launcher in MB, so rescale them here (if
      // possible).
      const parsed = parseFloat(value);
      if (isNaN(parsed)) {
         return value;
      }
      return (parsed * 1024.0).toString();
   }

   set(value: string): void {
      this.input.value = this.formatNumber(value);
   }
}
