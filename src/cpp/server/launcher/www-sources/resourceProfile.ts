/*
 * resourceProfile.ts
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

class ResourceProfileControl extends LauncherControl {
   constructor(readonly profiles: Array<ResourceProfile>) {
      super();
   }

   label(): string {
      return 'Resource Profile';
   }

   create(column: HTMLElement, group: HTMLElement): void {
      // Transform profile names like "custom" => "Custom" and "huge-memory"
      // => "Huge Memory".
      var prettifyName = (p) => p.replace(/[-_]/g, ' ').
         replace(/(^|\s)\S/g, (t) => t.toUpperCase());

      let select = <HTMLSelectElement>document.createElement('select');
      select.className = this.uiOptions.select_class;
      select.id = this.controlId;

      for (let profile of this.profiles) {
         let option = <HTMLOptionElement> document.createElement('option');
         option.text = profile.displayName ?? prettifyName(profile.name);
         option.value = profile.name;
         select.add(option);
      }

      select.addEventListener('change', () => {
        this.onChange?.(select.value);
      });

      this.select = select;
      group.appendChild(select);
   }

   isCustom(): boolean {
      return this.select?.
         options[this.select.selectedIndex].value === 'custom' ?? false;
   }

   profile(): string {
      return this.select?.options[this.select.selectedIndex].value;
   }

   limits(): Array<ResourceLimit> {
      const current = this.profile();
      for (let profile of this.profiles) {
         if (current == profile.name) {
            return profile.limits;
         }
      }
      return new Array<ResourceLimit>();
   }

   queue(): string | null {
      const current = this.profile();
      for (let profile of this.profiles) {
         if (current == profile.name) {
            return profile.queue;
         }
      }
      return null;
   }

   constraints(): Array<PlacementConstraint> {
      const current = this.profile();
      for (let profile of this.profiles) {
         if (current == profile.name) {
            return profile.placementConstraints ?? [];
         }
      }
      return new Array<PlacementConstraint>();
   }

   set(value: string): void {
      if (value === null) {
         return;
      }
      if (this.select !== null) {
         for (let i = 0; i < this.select.options.length; i++) {
            if (this.select.options[i].value === value) {
               this.select.selectedIndex = i;
               break;
            }
         }
      }
   }

   select: HTMLSelectElement = null;
}
