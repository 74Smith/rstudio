/*
 * launcher.ts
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

interface PlacementConstraint {
   name: string;
   value?: string;
}

interface ResourceLimit {
   type: string;
   value?: string;
   defaultValue?: string;
   maxValue?: string;
}

interface Cluster {
   name: string;
   placementConstraints: Array<PlacementConstraint>;
   queues: Array<string>;
   resourceLimits: Array<ResourceLimit>;
   supportsContainers: boolean; 
}

interface Version {
   major: number;
   minor: number;
}

interface InfoResult {
   clusters: Cluster[];
   result: boolean;
   version: Version;
}

interface LaunchSpec {
   cluster: string;
   container_image: string;
   placement_constraints: Array<PlacementConstraint>;
   queue: string;
   resource_limits: Array<ResourceLimit>;
}

class LauncherUI {
   constructor(host: HTMLElement) {
      this.host = host;
   }

   /** 
    * Initialize the launcher UI by loading the cluster information from the
    * server. 
    */
   initialize(): void {
      // Indicate that we're waiting for the server to return info (also
      // clears out any previous copy of the launcher UI from the host
      // element)
      this.host.innerText = "Loading...";

      // Request cluster information from the server
      const xhr = new XMLHttpRequest();
      xhr.open('get', 'spawner_rpc/get_info');
      xhr.onload = evt => {
         try {
            let info = JSON.parse(xhr.responseText)
            this.renderUI(info);
         } catch (e) {
            this.host.innerText = "Failed to parse result: " + xhr.responseText;
         }
      }
      xhr.onerror = evt => {
         this.host.innerText = xhr.statusText;
      }
      xhr.send();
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

   clearHint(input: HTMLInputElement, hint: HTMLElement, limit: ResourceLimit): void {
      // Reset the classes
      input.className = "form-control";
      hint.className = "form-text text-muted";
      if (typeof limit.maxValue === "string") {
         // Show the maximum value as the hint if we know it
         hint.innerText = "Maximum " + limit.maxValue + " " + this.resourceUnits(limit.type);
      } else {
         // If we don't have a max, hide the hint for now
         hint.style.display = "none";
      }
   }

   showError(input: HTMLInputElement, hint: HTMLElement, error: string): void {
      input.className = "form-control input-error";
      hint.className = "form-text text-muted input-error";
      hint.style.display = "";
      hint.innerText = error;
   }

   /**
    * Validate an input element associated with a resource limit.
    * @param input The input containing the value
    * @param limit The resource limit against which the value should be checked.
    */
   validateInput(input: HTMLInputElement, limit: ResourceLimit): boolean {

      // Locate the hint element
      let parent = input.parentElement.parentElement;
      let hints = parent.getElementsByTagName('small');
      if (hints.length === 0) {
         // If we have no hint, we can't validate.
         return true;
      }
      let hint = hints.item(0);

      // Trim the value and make sure that the user entered something. It's okay to enter nothing as
      // that'll just result in default behavior
      let value = input.value.trim();
      if (value === "") {
         this.clearHint(input, hint, limit);
         return true;
      }

      // First, make sure it's a number
      let num = parseInt(value);
      if (isNaN(num)) {
         this.showError(input, hint, "Enter a number.");
         return false;
      }

      // Zero/negatives don't make any sense for any resource limit
      if (num <= 0) {
         this.showError(input, hint, "Enter a number greater than 0.");
         return false;
      }

      // Validate the maximum value (but only if we have one)
      if (typeof limit.maxValue === "string") {
         let max = parseInt(limit.maxValue);
         if (!isNaN(max) && num > max) {
            this.showError(input, hint, "Enter a maximum of " + max + " " + this.resourceUnits(limit.type));
            return false;
         }
      }

      this.clearHint(input, hint, limit);
      return true;
   }

   /** 
    * Given information about the available clusters, creates the HTML
    * elements for interactively configuring a job.
    * @param info Cluster information as returned from the get_info endpoint.
    */
   renderUI(info: InfoResult): void {
      this.info = info;
      // Clean up the loading UI
      this.host.innerHTML = "";

      var form = document.createElement('form');
      form.className = "form-horizontal";

      let clusterGroup = document.createElement('div');
      clusterGroup.className = "form-group";

      // Create the label for the cluster select box
      let clusterLabel = document.createElement('label');
      clusterLabel.innerText = "Cluster";
      clusterLabel.className = "col-sm-3 control-label";
      clusterGroup.appendChild(clusterLabel);

      // Create a select box listing each cluster
      let clusterHost = document.createElement('div');
      clusterHost.className = "col-sm-6 input-group";
      this.cluster = document.createElement('select');
      this.cluster.className = "form-control";
      for (let cluster of info.clusters) {
         let option = <HTMLOptionElement> document.createElement('option');
         option.value = cluster.name;
         option.text = cluster.name;
         this.cluster.add(option);
      }

      // Change cluster options whenever cluster changes
      this.cluster.addEventListener("select", (evt) => {
         this.showClusterOptions(this.cluster.selectedIndex);
      });

      clusterHost.appendChild(this.cluster);
      clusterGroup.appendChild(clusterHost);

      form.appendChild(clusterGroup);

      // Append the fieldset hosting cluster-specific options; empty for now.
      this.options = document.createElement('fieldset');
      form.appendChild(this.options);

      this.host.appendChild(form);

      // Load the options for the first cluster
      this.showClusterOptions(this.cluster.selectedIndex);
   }

   /**
    * Redraws the cluster-specific options.
    */
   showClusterOptions(index: number): void {
      // Clear any previous options
      this.options.innerHTML = "";

      // Initialize control lists
      this.limits = new Array<HTMLInputElement>();
      this.constraints = new Array<HTMLElement>();

      // Short circuit when no options are available (so we don't draw an
      // empty Options group)
      let cluster = this.info.clusters[index];
      if (cluster.resourceLimits.length === 0 &&
         cluster.placementConstraints.length === 0 &&
         cluster.queues.length === 0) {
         return;
      }
      
      // Add legend 
      let legend = document.createElement('legend');
      legend.innerText = 'Options';
      legend.className = 'options';
      this.options.appendChild(legend);

      // Show the resource limits
      for (let limit of cluster.resourceLimits) {
         let limitGroup = document.createElement('div');
         limitGroup.className = "form-group";

         let description = "";
         let units = this.resourceUnits(limit.type);
         switch(limit.type) {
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

         // Create the label for the limit
         let resourceLabel = document.createElement('label');
         resourceLabel.className = "col-sm-3 control-label";
         resourceLabel.innerText = description;
         limitGroup.appendChild(resourceLabel);
         
         let inputCol = document.createElement('div');
         inputCol.className = "col-sm-6";

         let inputGroup = document.createElement('div');
         inputGroup.className = "input-group";

         // Add the control itself
         let resourceInput = document.createElement('input');
         resourceInput.type = "text";
         resourceInput.className = "form-control";
         inputGroup.appendChild(resourceInput);
         resourceInput.setAttribute("data-type", limit.type);
         if (typeof limit.defaultValue === "string") {
            // Show default value if supplied
            resourceInput.value = limit.defaultValue;
         }
         this.limits.push(resourceInput);

         // Add the units if we have them
         if (units !== "")
         {
            let resourceUnits = document.createElement('div');
            resourceUnits.innerText = units;
            resourceUnits.className = "input-group-addon";
            inputGroup.appendChild(resourceUnits);
         }
         inputCol.appendChild(inputGroup);

         // Add an input hint
         let hint = document.createElement('small');
         this.clearHint(resourceInput, hint, limit);
         inputCol.appendChild(hint);

         // Add a validation handler on blur
         resourceInput.addEventListener("blur", evt => {
            this.validateInput(resourceInput, limit);
         });

         limitGroup.appendChild(inputCol);
         this.options.appendChild(limitGroup);
      }

      // Show the placement constraints; process them into a list of key/value-lists
      let constraints : { [key: string]: Array<string>; } = {};
      for (let constraint of cluster.placementConstraints) {
         if (typeof constraints[constraint.name] === "undefined") {
            // Create the array of constraints if it doesn't exist
            constraints[constraint.name] = new Array<string>();
         }
         if (typeof constraint.value === "string") {
            // Apply value if defined
            constraints[constraint.name].push(constraint.value);
         }
      }

      // Add each constraint
      for (let constraint in constraints) {
         let constraintGroup = document.createElement('div');
         constraintGroup.className = "form-group";

         let constraintLabel = document.createElement('label');
         constraintLabel.className = "col-sm-3 control-label";
         constraintLabel.innerText = 
            constraint.substr(0, 1).toUpperCase() + constraint.substr(1);
         constraintGroup.appendChild(constraintLabel);

         // Create the host element for the constraint
         let constraintCol = document.createElement('div');
         constraintCol.className = "col-sm-6";
         let constraintHost = document.createElement('div');
         constraintHost.className = "input-group";
         let constraintValue: HTMLElement = null;

         if (constraints[constraint].length > 0) {
            // Constraint is a list; create a select box listing each constraint value
            let constraintSelect = <HTMLSelectElement>document.createElement('select');
            constraintSelect.className = "form-control";
            let defaultVal = <HTMLOptionElement> document.createElement('option');
            defaultVal.value = "";    // Provide a default (empty) choice
            defaultVal.text = "Default";
            constraintSelect.add(defaultVal);

            for (let val of constraints[constraint]) {
               let option = <HTMLOptionElement> document.createElement('option');
               option.value = val;
               option.text = val;
               constraintSelect.add(option);
            }
            constraintValue = constraintSelect;
         } else {
            // Constraint is free-form (no defined value); create a textbox instead
            let constraintInput = <HTMLInputElement>document.createElement('input');
            constraintInput.type = "text";
            constraintInput.className = "form-control";
            constraintValue = constraintInput;
         }

         // Remember the name of this constraint (as an attribute on the element), and add it to the
         // host
         constraintValue.setAttribute("data-name", constraint);
         this.constraints.push(constraintValue);
         constraintHost.appendChild(constraintValue);
         constraintCol.appendChild(constraintHost);
         constraintGroup.appendChild(constraintCol);
         this.options.appendChild(constraintGroup);
      }
   }

   /** 
    * Returns the user's choices for job launching; intended to be called when
    * the user clicks "OK" or similar.
    */
   getLaunchSpec(): LaunchSpec {
      let spec = <LaunchSpec>{};
      let selected = this.cluster.options[this.cluster.selectedIndex];
      spec.cluster = selected.value;

      // Populate selected placement constraints
      spec.placement_constraints = new Array<PlacementConstraint>();
      for (let constraint of this.constraints) {
         if (constraint.tagName === "select") {
            // Selection from a list of values
            let constraintSelect = <HTMLSelectElement> constraint;
            if (constraintSelect.selectedIndex === 0) {
               // The user has elected to omit this constraint (by selecting
               // the default value)
               continue;
            }

            // Insert the constraint
            spec.placement_constraints.push({
               name: constraintSelect.getAttribute("data-name"),
               value: constraintSelect.options[constraintSelect.selectedIndex].value
            });
         } else {
            // Free-form value entry
            let constraintInput = <HTMLInputElement> constraint;
            if (constraintInput.value === "") {
               // The user has elected to omit this constraint (by not entering a value for it)
               continue;
            }
            spec.placement_constraints.push({
               name: constraintInput.getAttribute("data-name"),
               value: constraintInput.value
            });
         }
      }

      // Populate selected resource limits
      spec.resource_limits = new Array<ResourceLimit>();
      for (let limit of this.limits) {
         if (limit.value === "") {
            // No user-entered value; the user has elected not to request
            // this resource
            continue;
         }
         spec.resource_limits.push({
            type: limit.getAttribute("data-type"),
            value: limit.value
         });
      }

      // Not currently supported
      spec.queue = "";
      spec.container_image = "";

      return spec;
   }

   host: HTMLElement;
   options: HTMLElement;
   cluster: HTMLSelectElement;
   limits: Array<HTMLInputElement>;
   constraints: Array<HTMLElement>;
   queue: HTMLSelectElement;
   info: InfoResult;
}

function launcherUi(host: HTMLElement) {
   let ui = new LauncherUI(host);
   ui.initialize();
   return ui;
}

