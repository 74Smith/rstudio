/*
 * labeled-control.ts
 *
 * Copyright (C) 2019 by RStudio, Inc.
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
      this.topDiv = document.createElement('div');
      this.topDiv.className = uiOptions.form_group_class;

      // where is next control element inserted?
      this.controlParent = this.topDiv;

      // label
      let clusterLabel = document.createElement('label');
      clusterLabel.innerText = labelText;
      clusterLabel.className = uiOptions.label_class;

      if (uiOptions.table_layout) {
         this.groupTable = document.createElement('table');
         this.groupTable.style.setProperty("cellspacing", "0");
         this.groupTable.style.setProperty("cellpadding", "0");
         this.row = this.groupTable.createTBody().insertRow();
         this.controlParent = this.row.insertCell();
      }
      this.controlParent.appendChild(clusterLabel);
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
         this.topDiv.appendChild(this.groupTable);
      }

      // single-use object (label and one control)
      this.controlParent = null;
   }

   public topDiv: HTMLDivElement;
   private groupTable: HTMLTableElement;
   private row: HTMLTableRowElement;
   private controlParent: HTMLElement;
}

