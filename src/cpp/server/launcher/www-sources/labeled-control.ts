/*
 * labeled-control.ts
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

/**
 * Implements labeled form control with optional table-based layout
 */
class LabeledFormControl {
   constructor(readonly uiOptions: LauncherUIOptions,
               labelText: string) {

      // div that holds the control (including optional table)
      this.host = document.createElement('div');
      this.host.className = uiOptions.form_group_class;
      this.host.id = LabeledFormControl.idFromLabel(labelText).replace('rstudio_label_', 'rstudio_group_'); 

      // where is next control element inserted?
      this.controlParent = this.host;

      // generate an element id; the form control added via addControl must query
      // for this and use it as its id
      this.controlId = LabeledFormControl.idFromLabel(labelText);

      // label
      let label = document.createElement('label');
      label.innerText = labelText;
      label.className = uiOptions.label_class;
      label.htmlFor = this.controlId;

      // Allow word-breaking (labels are arbitrary and unbroken words can create very unsightly
      // layouts)
      label.style.wordWrap = "break-word";

      if (uiOptions.table_layout) {
         this.groupTable = document.createElement('table');
         this.groupTable.setAttribute("role", "presentation");
         this.groupTable.style.setProperty("cellspacing", "0");
         this.groupTable.style.setProperty("cellpadding", "0");
         this.groupTable.createTFoot();
         this.row = this.groupTable.createTBody().insertRow();
         this.controlParent = this.row.insertCell();
      }
      this.controlParent.appendChild(label);
   }

   addControl(controlElement: HTMLElement): void {
      if (this.controlParent === null) {
         console.log("Assertion failure: incorrect usage of LabeledFormControl");
         return;
      }
      if (this.uiOptions.table_layout) {
         this.controlParent = this.row.insertCell();
      }

      this.controlParent.appendChild(controlElement);

      if (this.uiOptions.table_layout) {
         this.host.appendChild(this.groupTable);
      }

      // single-use object (label and one control)
      this.controlParent = null;
   }

   /**
    * Modify a string so it can be used as part of an element identifier
    *
    * @param text
    */
   private static idSafeString(text: string): string {
      // replace all non-alphanumerics with underscores
      var id = text.replace(/[^a-zA-Z0-9]/g, "_");

      // collapse multiple underscores to a single underscore
      id = id.replace(/_+/g, "_");

      // clean up leading/trailing underscores
      id = id.replace(/^_+/g, "");
      id = id.replace(/_+$/g, "");

      // convert to lowercase and return
      return id.toLowerCase();
   }

   /**
    * Create an element identifier based on a label string
    *
    * @param label
    */
   private static idFromLabel(label: string): string {
      return "rstudio_label_" + LabeledFormControl.idSafeString(label);
   }

   public host: HTMLDivElement;
   private groupTable: HTMLTableElement;
   private row: HTMLTableRowElement;
   private controlParent: HTMLElement;
   readonly controlId: string;
}

