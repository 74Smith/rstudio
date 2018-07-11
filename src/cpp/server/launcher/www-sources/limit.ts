/*
 * limit.ts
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

class LimitInput {
   constructor(input: HTMLInputElement, hint: HTMLElement, limit: ResourceLimit, units: string) {
      this.input = input;
      this.hint = hint;
      this.limit = limit;
      this.units = units;

      // Validate when focus leaves the input element
      this.input.addEventListener("blur", evt => {
         this.validateInput();
      });

      // Set initial value for hint
      this.clearHint();
   }

   clearHint(): void {
      // Reset the classes
      this.input.className = "form-control";
      this.hint.className = "form-text text-muted";
      if (typeof this.limit.maxValue === "string") {
         // Show the maximum value as the hint if we know it
         this.hint.innerText = "Maximum " + this.limit.maxValue + " " + this.units;
      } else {
         // If we don't have a max, hide the hint for now
         this.hint.style.display = "none";
      }
   }

   showError(error: string): void {
      this.input.className = "form-control input-error";
      this.hint.className = "form-text text-muted input-error";
      this.hint.style.display = "";
      this.hint.innerText = error;
   }

   /**
    * Validate the input; returns true if it's valid, false otherwise. Has the side effect of
    * updating the validation UI.
    */
   validateInput(): boolean {

      // Trim the value and make sure that the user entered something. It's okay to enter nothing as
      // that'll just result in default behavior
      let value = this.input.value.trim();
      if (value === "") {
         this.clearHint();
         return true;
      }

      // First, make sure it's a number
      let num = parseInt(value);
      if (isNaN(num)) {
         this.showError("Enter a number.");
         return false;
      }

      // Zero/negatives don't make any sense for any resource limit
      if (num <= 0) {
         this.showError("Enter a number greater than 0.");
         return false;
      }

      // Validate the maximum value (but only if we have one)
      if (typeof this.limit.maxValue === "string") {
         let max = parseInt(this.limit.maxValue);
         if (!isNaN(max) && num > max) {
            this.showError("Enter a maximum of " + max + " " + this.units);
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
      return this.input.value.trim();
   }

   input: HTMLInputElement;
   hint: HTMLElement;
   limit: ResourceLimit;
   units: string;
}
