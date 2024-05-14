/*
 * image.ts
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

/**
 * Represents a control which allows the selection of a container image. There are four different
 * ways this control can be rendered, depending on the circumstances:
 *
 * 1. Select
 *
 *    When the user must choose from a finite set of images, and unknown images are not allowed, we
 *    show a select box with a list.
 *
 * 2. Combo
 *
 *    When the user can either choose from a list of images or specify their own, we draw a select,
 *    with an "Other..." entry which puts the control into freeform entry mode. The control can be
 *    toggled back and forth between freeform entry mode and list selection mode.
 *
 * 3. Freeform
 *    
 *    When there is no list of images, and unknown images are allowed, we draw a plain text entry
 *    box.
 *
 * 4. Fixed
 *  
 *    If there's no list of images, and unknown images aren't allowed,  but we _do_ know the default
 *    image, then can show the default image as a non-editable value.
 */
class ImageControl extends LauncherControl {
   constructor(readonly images: Array<Image>, 
               readonly defaultImage: string, 
               readonly allowUnknown: boolean,
               readonly lastUsedImage: string | undefined) {
      super();
   }

   create(column: HTMLElement, group: HTMLElement): void {
      this.group = group;
      if (this.images && this.images.length > 0) {
         this.buildSelect();
      } else if (this.allowUnknown) {
         this.buildInput();
      } else if (this.defaultImage) {
         this.buildFixed();
      }
   }

   buildSelect(): void {
      // Clear previous inputs (for switching modes)
      this.clear();

      // If we have a list of images, build a selectbox
      this.select = document.createElement('select');
      this.select.className = this.uiOptions.select_class;
      this.select.id = this.controlId;
      this.select.addEventListener("change", () => {
        this.onChange?.(this.select.value);
      })

      // If the default is unspecified, create a default option so users can start jobs without
      // specifying the image
      if (!this.defaultImage) {
         const def = <HTMLOptionElement> document.createElement('option');
         def.value = "";
         def.text = "Default";
         this.select.add(def);
      }

      const lastUsedInImages = !!this.images.find(i => i.image === this.lastUsedImage);

      // If the last-used image was a custom one, we add it to the list.
      if (this.lastUsedImage !== undefined && this.allowUnknown && !lastUsedInImages) {
         const image: Image = { image: this.lastUsedImage, workbenches: new Map() };
         this.images.push(image);
      }

      // Sort images and organise them into optgroup sections based on their
      // registry & path. This makes it easier to navigate image names, which
      // can otherwise be very long.

      const imageGroups: Record<string, string[]> = {};
      const addImageToGroup = (prefix: string, image: string) => {
         if (imageGroups[prefix] !== undefined) {
            imageGroups[prefix].push(image);
            return;
         }
         imageGroups[prefix] = [ image ];
      };

      for (const val of this.images) {
         const lastSlash = val.image.lastIndexOf("/");
         if (lastSlash === -1) {
            addImageToGroup("", val.image);
            continue;
         }
         const prefix = val.image.slice(0, lastSlash);
         addImageToGroup(prefix, val.image);
      }

      // Order the sections alphabetically but put the empty section (i.e. the
      // global namespace) last.
      const groups = Object.keys(imageGroups).sort((a:string, b:string) => {
         return a === "" ? 1 : a.localeCompare(b);
      });

      // If we only have the global namespace -- most likely because we're using
      // Singularity images, rather than OCI ones -- use a friendlier group
      // name.
      const emptyGroupTitle = groups.length === 1 ? "Available images" : "Other";

      for (const group of groups) {
         const optgroup = <HTMLOptGroupElement> document.createElement('optgroup');
         optgroup.label = group === "" ? emptyGroupTitle : group;

         // Sort images alphabetically.
         imageGroups[group].sort((a:string, b:string) => a.localeCompare(b));

         for (const image of imageGroups[group]) {
            const option = <HTMLOptionElement> document.createElement('option');
            option.value = image;
            // Strip the group prefix from the image's label.
            option.text = group === "" ? image : image.replace(group + "/", "");
            if (image === this.lastUsedImage) {
               option.selected = true;
            }
            if (image === this.defaultImage) {
               option.selected = option.selected || !lastUsedInImages;
               option.text += " (default)";   // Indicate the default
               optgroup.insertBefore(option, optgroup.firstElementChild);
            } else {
               optgroup.appendChild(option);
            }
         }

         this.select.appendChild(optgroup);
      }

      // If unknown images are allowed, add an option for freeform entry
      if (this.allowUnknown) {
         const optgroup = <HTMLOptGroupElement> document.createElement('optgroup');
         optgroup.label = "Custom image";
         const other = <HTMLOptionElement> document.createElement('option');   
         other.value = "other";
         other.text = "Enter custom image";
         optgroup.appendChild(other);
         this.select.appendChild(optgroup);
         this.select.addEventListener('change', () => {
            // When the last option is selected, show the UI for freeform entry
            if (this.select.selectedIndex === this.select.options.length - 1) {
               this.buildInput();
               this.onChange?.(this.input.value);
            }
         });
      }

      this.group.appendChild(this.select);
      this.onChange?.(this.select.firstChild?.textContent || '');
   }

   // switch "Image" display back to a list (undo "Other...")
   showImageList(): void {
      this.buildSelect();
      this.onChange?.(this.select.value);
   }

   buildInput(): void {
      // Clear previous inputs (for switching modes)
      this.clear();

      this.input = document.createElement('input');
      this.input.type = "text";
      this.input.className = this.uiOptions.textbox_class;
      this.input.id = this.controlId;
      this.input.addEventListener('change', () => {
        this.onChange?.(this.input.value);
      });
      this.group.appendChild(this.input);

      if (this.images && this.images.length > 0) {
         // If we have a list of images, create a link to show them (this is effectively just a way
         // to let users undo "Other..."
         const more = document.createElement('a');
         more.className = this.uiOptions.link_label_class;
         more.tabIndex = 0;
         more.textContent = "Show list";
         more.addEventListener('click', this.showImageList.bind(this));
         more.addEventListener('keydown', (ev: KeyboardEvent) => {
            if (ev.key === "Enter") {
               this.showImageList();
            }
         });
         this.group.appendChild(more);
      } else {
         // No image list present, so hint at the default image if we know it
         if (this.defaultImage) {
            this.input.placeholder = this.defaultImage;
         } else {
            this.input.placeholder = "Default";
         }
      }
   }

   buildFixed(): void {
      const fixed = document.createElement('p');
      fixed.id = this.controlId;
      if (this.defaultImage) {
         // We know the default image; list it
         this.fixed = this.defaultImage;
         fixed.textContent = this.defaultImage;
      } else {
         // We don't know the default image; just show "Default"
         this.fixed = "";
         fixed.textContent = "Default";
      }
      this.group.appendChild(fixed);
   }
   
   value(): string {
      if (this.select)
         return this.select.options[this.select.selectedIndex].value;
      else if (this.input) {
         if (this.input.value.length == 0 && 
             this.input.placeholder.length != 0) {
            // user did not change the default - use it
            return this.input.placeholder;
         }
         return this.input.value.trim();
      }
      else if (this.fixed)
         return this.fixed;
      return "";
   }

   set(value: string, add: boolean): void {
      if (this.select) {
         let found = false;
         for (let i = 0; i < this.select.options.length; i++) {
            if (this.select.options[i].value === value) {
               this.select.selectedIndex = i;
               this.select.options[i].text += " (current)";
               found = true;
               break;
            }
         }

         // Value not in list, add it here if allowed
         if (!found && add) {
            const option = document.createElement('option');
            option.value = value;
            option.text = value + " (current)";
            this.select.prepend(option);
            this.select.selectedIndex = 0;
         }
      } else if (this.input && add) {
         this.input.value = value;
      } 
      this.onChange?.(value)
   }

   label(): string {
      return "Image";
   }

   clear(): void {
      this.group.innerHTML = "";
      this.select = null;
      this.input = null;
   }

   select: HTMLSelectElement;
   input: HTMLInputElement;
   group: HTMLElement;
   fixed: string;
}

