/*
 * launcher.ts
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
/// <reference path="limit.ts" />
/// <reference path="queue.ts" />
/// <reference path="image.ts" />
/// <reference path="placement.ts" />
/// <reference path="resource.ts" />
/// <reference path="labeled-control.ts" />
/// <reference path="resourceProfile.ts" />
/// <reference path="databricks.ts" />
/// <reference path="snowflake.ts" />

class LauncherUI {

   private onLaunchSpecModified: (spec: LaunchSpec) => void;
   private onUiRender: (info: InfoResult, uiOptions: LauncherUIOptions) => void;
   private sessionPrereqs = { 
     lang: true,
     databricks: true,
     snowflake: true
   };

   constructor(readonly host: HTMLElement,
               readonly rpcUrlPrefix: string | (() => Promise<string>),
               readonly input: LaunchInput,
               public uiOptions?: LauncherUIOptions) { }

   canStartSession() {
     for (const key in this.sessionPrereqs) {
       if (!this.sessionPrereqs[key]) { return false; }
     }
     return true;
   }

   /**
    * Initialize the launcher UI by loading the cluster information from the
    * server. 
    */
   async initialize() {
      // Indicate that we're waiting for the server to return info (also
      // clears out any previous copy of the launcher UI from the host
      // element)
      this.host.textContent = "Loading...";

      // set default UI options (bootstrap layout/session launching)
      this.availableClusters = [];

      this.uiOptions = {
        fieldset_class: "",
        form_group_class: "form-group",
        input_addon_class: "input-group-addon",
        input_hint_class: "form-text text-muted",
        input_hint_error_class: "form-text text-muted input-error",
        job_name_label: "Session Name",
        job_name_placeholder: "New Session",
        label_class: "col-sm-3 control-label",
        link_label_class: "",
        select_class: "form-control",
        show_legend: true,
        table_layout: false,
        textbox_class: "form-control",
        textbox_error_class: "form-control input-error",
        ...this.uiOptions,
      };

      // Read the CSRF token from the document head
      const metas = document.getElementsByTagName("meta");
      let csrfToken = "";

      // tslint is too dumb to realize that 'metas' is a NodeListOf<>, which is not iterable and
      // therefore can't use the simpler for..of form it prefers.
      // tslint:disable:prefer-for-of
      for (let i = 0; i < metas.length; i++) {
         if (metas[i].getAttribute("name") === "rs-csrf-token") {
            const val = metas[i].getAttribute("content");
            if (val != null) {
               csrfToken = val;
            }
         }
      }

      if (typeof this.rpcUrlPrefix === 'function') {
        const resultText = await this.rpcUrlPrefix();
        let result: Object = null;
        try {
          result = JSON.parse(resultText);
        } catch (e) {
          this.host.textContent = "Failed to parse result: " + resultText;
          console.error(e);
          return;
        }

        try {
          this.renderUI(<InfoResult> result, this.uiOptions);
          this.onLaunchSpecModified?.(this.getLaunchSpec());
        } catch (e) {
          this.host.textContent = "Failed to render UI from server result: " + JSON.stringify(result, null, 2);
          console.error(e);
        }
        return;
      } 

      // Request cluster information from the server
      const xhr = new XMLHttpRequest();
      xhr.open('post', this.rpcUrlPrefix + '/job_launcher_rpc/get_info');
      xhr.setRequestHeader('Content-Type', 'application/json');
      xhr.timeout = 30000;

      // only set CSRF token header if we successfully read a token
      // if this page was requested cross-origin (e.g. Desktop Pro),
      // it is possible that no CSRF token is available
      if (csrfToken !== "") {
        xhr.setRequestHeader('X-RS-CSRF-Token', csrfToken);
      }

      xhr.onload = () => {
        let result: Object = null;

        // Parse the result
        try {
          result = JSON.parse(xhr.responseText);
        } catch (e) {
          this.host.textContent = "Failed to parse result: " + xhr.responseText;
          return;
        }

        // If it looks like an error, show the error in a reasonable way
        if (result.hasOwnProperty("error")) {

          // Log the result to the debug console
          console.log("Failed to execute job_launcher_rpc/get_info");
          console.log(result);

          // Show error details to user
          this.renderError((<ErrorResult>result).error);
          return;
        }

        // Otherwise, render the result
        try {
          this.renderUI(<InfoResult> result, this.uiOptions);
          this.onLaunchSpecModified?.(this.getLaunchSpec());
        } catch (e) {
          this.host.textContent = "Failed to render UI from server result: " + xhr.responseText;
        }
      }
      xhr.onerror = () => {
        this.host.textContent = xhr.statusText;
      }
      xhr.send(JSON.stringify({method: "get_info"}));
   }

   public setOnLaunchSpecModified(value: (spec: LaunchSpec) => void) {
      this.onLaunchSpecModified = value;
   }

   public setOnUiRender(value: (info: InfoResult, uiOptions: LauncherUIOptions) => void) {
      this.onUiRender = value;
   }

   /**
    * Renders an error (in place of the session launch UI)
    */
   renderError(error: ServerError) {
      // Clean up any previous content
      this.host.innerHTML = "";

      // Draw a bar with the server error
      let bar = document.createElement('div');
      bar.className = "alert alert-danger";
      bar.textContent = "Error " + error.code + ": " + error.message;
      this.host.appendChild(bar);

      // Show the detailed error beneath
      let msg = document.createElement('p');
      msg.textContent = error.error.category + " error " + error.error.code + ": " +
         error.error.message;
      this.host.appendChild(msg);
   }

   /** 
    * Given information about the available clusters, creates the HTML. By default
    * layout is done via bootstrap classes, but can be overridden to support
    * table-based layout and Gwt styles when hosted in the IDE.
    */
   renderUI(info: InfoResult, uiOptions: LauncherUIOptions): void {
      this.info = info;

      // Clean up the loading UI
      this.host.innerHTML = "";

      let form = document.createElement('form');
      form.className = "form-horizontal";

      // Create the session name input
      let nameControl = new LabeledFormControl(this.uiOptions, uiOptions.job_name_label);

      let nameHost = document.createElement('div');
      nameHost.className = "col-sm-6 input-group";
      let nameInput = <HTMLInputElement>document.createElement('input');
      nameInput.type = "text";
      nameInput.placeholder = uiOptions.job_name_placeholder;
      nameInput.maxLength = 30;
      nameInput.className = this.uiOptions.textbox_class;
      nameInput.id = nameControl.controlId;
      nameHost.appendChild(nameInput);

      this.name = nameInput;
      nameControl.addControl(nameHost);
      form.appendChild(nameControl.host);

      // add an event listener to the name textbox to inform us
      // when the user has manually changed its text
      let dirty = false;
      nameInput.addEventListener("change", () => {
        dirty = true;
      });

      // Create the workbench selection control
      let workbenchControl = new LabeledFormControl(this.uiOptions, "Editor");

      // Create a select box listing each workbench
      let workbenchHost = document.createElement('div');
      workbenchHost.className = "col-sm-6 input-group";
      this.workbench = document.createElement('select');
      this.workbench.id = workbenchControl.controlId;

      if (!this.input.show_workbenches) {
        workbenchControl.host.style.display = "none";
      }

      const allWorkbenches = Object.keys(info.workbenches);
      const filteredWorkbenches = this.input.workbenches.filter(workbench => allWorkbenches.indexOf(workbench) !== -1 );
      this.input.workbenches = filteredWorkbenches;

      this.workbench.className = this.uiOptions.select_class;
      for (let workbench of filteredWorkbenches) {
         let option = <HTMLOptionElement> document.createElement('option');
         option.value = workbench;
         option.text = workbench;
         this.workbench.add(option);
      }

      // Set the auto-generated name based on the selected workbench
      nameInput.value = this.input.default_names[0];
      this.workbench.addEventListener("change", (evt) => {
        let target: any = evt.target;

        if (!dirty) {
          nameInput.value = this.input.default_names[target.selectedIndex] || this.input.default_names[0];
        }

        // Repopulate the available clusters based on selected workbench
        this.populateAvailableClusters(filteredWorkbenches[target.selectedIndex]);

        // redraw the cluster info
        this.showClusterOptions(this.cluster.selectedIndex);

        this.onLaunchSpecModified?.(this.getLaunchSpec());
     });

      // default to index 0
      this.workbench.selectedIndex = 0;
      const workbenchName = this.input.workbenches[0];

      // Add workbench selector to form
      workbenchHost.appendChild(this.workbench);
      workbenchControl.addControl(workbenchHost);
      form.appendChild(workbenchControl.host);

      // Create the cluster selection control
      let clusterControl = new LabeledFormControl(this.uiOptions, "Cluster");

      // Create a select box listing each cluster
      let clusterHost = document.createElement('div');
      clusterHost.className = "col-sm-6 input-group";
      this.cluster = document.createElement('select');
      this.cluster.id = clusterControl.controlId;
      this.cluster.className = this.uiOptions.select_class;

      // populate the available clusters for the default workbench
      this.populateAvailableClusters(workbenchName);

      // Hide the cluster widget entirely when there is only one cluster. This
      // is a common configuration (probably the most common), and it doesn't
      // benefit end users to know their sessions are launched on e.g. "Local"
      // or "Kubernetes" when that's the only option -- we're just leaking
      // implementation details.
      const controlClusterVisibility = () => {
         const hide = this.availableClusters.length === 1;
         clusterControl.host.style.display = hide ? 'none' : '';
         clusterControl.host.ariaHidden = `${hide}`;
      }
      controlClusterVisibility();
      this.workbench.addEventListener("change", controlClusterVisibility);

      // Change cluster options whenever cluster changes
      this.cluster.addEventListener("change", () => {
         this.showClusterOptions(this.cluster.selectedIndex);
         this.onLaunchSpecModified?.(this.getLaunchSpec());
      });

      clusterHost.appendChild(this.cluster);

      clusterControl.addControl(clusterHost);
      form.appendChild(clusterControl.host);

      // Create the AWS Role selection control, if applicable
      if (this.input.aws_roles && this.input.aws_roles.length > 0) {
         let awsRoleControl = new LabeledFormControl(this.uiOptions, 'AWS Role');
         this.awsRole = document.createElement('select');
         this.awsRole.id = awsRoleControl.controlId;
         this.awsRole.className = this.uiOptions.select_class;
         this.awsRole.addEventListener('change', () => {
             this.onLaunchSpecModified?.(this.getLaunchSpec());
         });
         for (const role of this.input.aws_roles) {
             let option = <HTMLOptionElement> document.createElement('option');
             option.value = role;
             option.text = role;
             this.awsRole.add(option);
         }
         let option = <HTMLOptionElement> document.createElement('option');
         option.value = 'None';
         option.text = 'None';
         this.awsRole.add(option);

         let awsRoleHost = document.createElement('div');
         awsRoleHost.className = "col-sm-6 input-group";
         awsRoleHost.appendChild(this.awsRole);
         awsRoleControl.addControl(awsRoleHost);
         form.appendChild(awsRoleControl.host);
         if (this.input.default_aws_role !== null) {
            this.awsRole.value = this.input.default_aws_role || 'None';
         }

         const controlVisibility = () => {
            const workbench = this.input.workbenches[this.workbench.selectedIndex];
            const hide = workbench !== 'RStudio' && workbench !== 'VS Code';
            awsRoleControl.host.style.display = hide ? 'none' : '';
            awsRoleControl.host.ariaHidden = `${hide}`;
         }

         this.workbench.addEventListener("change", controlVisibility)
      }

      // Create the Databricks Workspace control, if applicable
      if (this.input.databricks_instances && this.input.databricks_instances.length > 0) {
         const databricksInstance = new DatabricksInstanceControl(
            this.input.databricks_instances,
            this.input.default_databricks_instance);

         this.databricksInstance = databricksInstance;

         const control = databricksInstance.make(this.uiOptions)
         form.appendChild(control);
        
         const placeholder = document.createElement('div');
         this.sessionPrereqs.databricks = this.databricksInstance.instance()?.authenticated ?? true;

         databricksInstance.onChange = () => {
            const instance = databricksInstance.instance();
            if (!instance) { 
              this.sessionPrereqs.databricks = true;
              this.onLaunchSpecModified?.(this.getLaunchSpec());
              return;
            }
            this.sessionPrereqs.databricks = instance.authenticated;
            this.onLaunchSpecModified?.(this.getLaunchSpec());
         };

         const controlVisibility = (noUpdate = false) => {
            const workbench = this.input.workbenches[this.workbench.selectedIndex];
            const hide = workbench !== 'RStudio' && workbench !== 'VS Code';
            try { form.replaceChild(hide ? placeholder : control, hide ?  control : placeholder); } 
            catch (e) { /* do nothing */ }

            if (!hide) {
               if (!noUpdate) { databricksInstance.onChange(); }
            } else {
               this.sessionPrereqs.databricks = true;
               if (!noUpdate) { this.onLaunchSpecModified?.(this.getLaunchSpec()); }
            }
         }

         controlVisibility(true);
         this.workbench.addEventListener("change", () => { controlVisibility(); })

      }

      // Create the Snowflake account control, if applicable
      if (this.input.snowflake_accounts && this.input.snowflake_accounts.length > 0) {
         const snowflakeAccount = new SnowflakeAccountControl(
            this.input.snowflake_accounts,
            this.input.default_snowflake_account);

         const control = snowflakeAccount.make(this.uiOptions)
         form.appendChild(control);

         const placeholder = document.createElement('div');
         this.sessionPrereqs.snowflake = snowflakeAccount.account()?.authenticated ?? true;

         snowflakeAccount.onChange = () => {
            const account = snowflakeAccount.account();
            if (!account) {
              this.sessionPrereqs.snowflake = true;
              this.onLaunchSpecModified?.(this.getLaunchSpec());
              return;
            }
            this.sessionPrereqs.snowflake = account.authenticated;
            this.onLaunchSpecModified?.(this.getLaunchSpec());
         };

         const controlVisibility = (noUpdate = false) => {
            const workbench = this.input.workbenches[this.workbench.selectedIndex];
            const hide = workbench !== 'RStudio' && workbench !== 'VS Code';
            try {
               form.replaceChild(hide ? placeholder : control, hide ? control : placeholder);
            } catch (e) { /* do nothing */ }

            if (!hide) {
               if (!noUpdate) {
                  snowflakeAccount.onChange();
               }
            } else {
               this.sessionPrereqs.snowflake = true;
               if (!noUpdate) {
                  this.onLaunchSpecModified?.(this.getLaunchSpec());
               }
            }
         }

         controlVisibility(true);
         this.snowflakeAccount = snowflakeAccount;
         this.workbench.addEventListener("change", () => controlVisibility());
      }

      // Append the fieldset hosting cluster-specific options; empty for now.
      this.options = document.createElement('fieldset');
      if (uiOptions.fieldset_class.length > 0)
         this.options.className = this.uiOptions.fieldset_class;
      form.appendChild(this.options);

      this.host.appendChild(form);

      // Load the options for the first cluster
      this.showClusterOptions(this.cluster.selectedIndex);
      this.onUiRender?.(info, uiOptions); 
   }

   hasCollection(collection: Array<any>): boolean {
      return typeof collection !== "undefined" &&
             collection !== null && 
             collection.length > 0;
   }

   /**
    * Populates the cluster list with the available clusters for this workbench
    */
   populateAvailableClusters(workbench: string) : void {
      // Remove all elements first before adding the applicable choices back in
      for (let i = this.cluster.options.length -1; i >= 0; i--) {
         this.cluster.remove(i);
      }

      // Filter out the clusters to only show the available clusters for this selected workbench
      const filterFunc = (property, item) =>  {
         const workbenchInfo = item.workbenches[workbench];
         if (workbenchInfo) {
            return workbenchInfo[property];
         }
         return false;
      };

      switch (this.input.show_clusters) {
         case ShowClusterType.Interactive:
            this.availableClusters = this.info.clusters.filter(filterFunc.bind(this, "supports_interactive_sessions"));
            break;
         case ShowClusterType.NonInteractive:
            this.availableClusters = this.info.clusters.filter(filterFunc.bind(this, "supports_adhoc_jobs"));
            break;
         case ShowClusterType.All:
         default:
            let sessionClusters = this.info.clusters.filter(filterFunc.bind(this, "supports_interactive_sessions"));
            let adhocClusters = this.info.clusters.filter(filterFunc.bind(this, "supports_adhoc_jobs"));
            this.availableClusters = sessionClusters.concat(adhocClusters);
            break;
      }

      // Sort the clusters so they're always displayed in the same order
      this.availableClusters.sort((a:Cluster, b:Cluster) => {return a.name.localeCompare(b.name)});

      // Get the workbench's default cluster
      let workbenchObj = this.info.workbenches[workbench];
      let defaultCluster = "";
      if (workbenchObj)
         defaultCluster = workbenchObj.default_cluster;

      // Populate the dropdown with the available clusters
      for (let cluster of this.availableClusters) {
         let option = <HTMLOptionElement> document.createElement('option');
         option.value = cluster.name;
         option.text = cluster.name;
         if (this.resuming()) {
            // Reading an existing launch spec, use its cluster
            if (cluster.name === this.input.launch_spec.cluster) {
               option.selected = true;
            }
         } else {
            // We're not reading an existing launch spec, so select the default cluster
            if (cluster.name === defaultCluster) {
               option.selected = true;
            }
         }
         this.cluster.add(option);
      }
   }

   /**
    * Redraws the cluster-specific options.
    */
   showClusterOptions(index: number): void {
      // Clear any previous options
      this.options.innerHTML = "";
      
      // clear out any image information for previously selected cluster
      this.image = null;
      
      // Initialize control lists
      this.limits = new Array<ResourceControl>();
      this.constraints = new Array<PlacementControl>();

      const cluster = this.availableClusters[index];
      if (!cluster) { return; }

      // Populate the allowed list of images for the selected workbench
      const workbench = this.input.workbenches[this.workbench.selectedIndex];

      // Get the currently selected workbench's default cluster image
      const workbenchObj = this.info.workbenches[workbench];
      this.sessionPrereqs.lang = workbenchObj.lang?.available ?? true;
      if (!this.sessionPrereqs.lang && workbenchObj.lang) {
        let sessionName = workbench;
        if (sessionName === "RStudio") {
          sessionName += " Pro"
        }

        const lang = workbenchObj.lang.name;
        let url = "";
        if (lang === "Jupyter") {
          url = "https://docs.posit.co/ide/server-pro/integration/jupyter-standalone.html";
        } else if (lang === "R") {
          url = "https://docs.posit.co/resources/install-r/";
        } else if (lang === "code-server") {
          url = "https://docs.posit.co/ide/server-pro/vscode_sessions/installation.html"
        }

        // Clear any existing content
        this.options.innerHTML = "";

        // Create first break element
        const br1 = document.createElement('br');
        this.options.appendChild(br1);

        // Create first paragraph with error message
        const p1 = document.createElement('p');
        p1.textContent = `${sessionName} Sessions cannot be started because a necessary dependency is not installed: ${lang}. Please contact your system administrator for assistance.`;
        this.options.appendChild(p1);

        // Create second break element
        const br2 = document.createElement('br');
        this.options.appendChild(br2);

        // Create second paragraph with link if URL is available
        if (url) {
          const p2 = document.createElement('p');

          const textNode = document.createTextNode(`More details about installing ${lang} can be found `);
          p2.appendChild(textNode);

          const link = document.createElement('a');
          link.href = url;
          link.target = "_blank";
          link.textContent = "here";
          p2.appendChild(link);

          p2.appendChild(document.createTextNode('.'));
          this.options.appendChild(p2);
        }
        // No more need for this comment since we're not using template literals
        // prevent vim/neovim syntax highlighting from breaking below this line
        // it doesn't play well with multi-line template literals
        return;
      }

      const filterFunc = (property, item) =>  {
         const workbenchInfo = item.workbenches[workbench];
         if (workbenchInfo) {
            return workbenchInfo[property];
         }
         return false;
      };

      let availableImages : Image[] = [];
      switch (this.input.show_clusters) {
         case ShowClusterType.Interactive:
            availableImages = cluster.images.filter(filterFunc.bind(this, "supports_interactive_sessions"));
            break;
         case ShowClusterType.NonInteractive:
            availableImages = cluster.images.filter(filterFunc.bind(this, "supports_adhoc_jobs"));
            break;
         case ShowClusterType.All:
         default:
            let sessionImages = cluster.images.filter(filterFunc.bind(this, "supports_interactive_sessions"));
            let adhocImages = cluster.images.filter(filterFunc.bind(this, "supports_adhoc_jobs"));
            availableImages = sessionImages.concat(adhocImages);
            break;
      }

      // Short circuit when no options are available (so we don't draw an
      // empty Options group)
      if (!this.hasCollection(cluster.resourceLimits) &&
          !this.hasCollection(cluster.resourceProfiles) &&
          !this.hasCollection(cluster.placementConstraints) &&
          !this.hasCollection(cluster.queues) &&
          !this.hasCollection(availableImages)) {
            this.resourceProfile = null;
         return;
      }
      
      // Add legend
      if (this.uiOptions.show_legend) {
         let legend = document.createElement('legend');
         legend.textContent = 'Cluster Options';
         legend.className = 'options';
         this.options.appendChild(legend);
      }

      // Show resource profiles, if available.
      if (this.hasCollection(cluster.resourceProfiles) && cluster.resourceProfiles.length > 0) {
         let control = new ResourceProfileControl(cluster.resourceProfiles);
         control.onChange = () => {
            // Enabled/disable resource limit sections, if any.
            if (control.isCustom()) {
               for (const elem of this.limitElements) {
                  elem.input.disabled = false;
               }
               if (this.queue) {
                  this.queue.select.disabled = false;
               }
               if (this.constraintControls) {
                  for (const cc of this.constraintControls) {
                     cc.enable();
                  }
               }
            } else {
               for (const elem of this.limitElements) {
                  elem.input.disabled = true;
                  for (const plimit of control.limits()) {
                     // Set the resource limit's value to what is used in the
                     // profile. This has the effect of surfacing
                     // resource-related information about the resource profile
                     // to the user, regardless of what the profile is called.
                     if (elem.limit.type == plimit.type) {
                        elem.set(plimit.value);
                     }
                  }
               }
               const queue = control.queue();
               if (queue)
               {
                  this.queue.select.disabled = true;
                  this.queue.set(queue);
               }
               if (this.constraintControls) {
                  for (const cc of this.constraintControls) {
                     // Constraints may vary by profile, so ensure unrelated
                     // constraints don't remain disabled when switching between
                     // them.
                     cc.enable();
                     for (const pc of this.resourceProfile.constraints()) {
                        if (cc.name === pc.name) {
                           cc.set(pc.value);
                           cc.disable();
                        }
                     }
                  }
               }
            }
            // This should trigger a reflow of content so that newly-disabled or
            // enabled limits don't cause visual artifacts.
            this.onLaunchSpecModified?.(this.getLaunchSpec());
         };
         this.resourceProfile = control;
         this.options.appendChild(control.make(this.uiOptions));

         // Copy the resource profile from the previous launch spec, if
         // applicable.
         if (this.resuming()) {
            if (this.input.launch_spec.resource_profile) {
               control.set(this.input.launch_spec.resource_profile);
            } else if (this.input.launch_spec.resource_limits.length > 0) {
               // When resuming sessions that had resource limits but no profile
               // (perhaps because profiles were just enabled by an admin), use
               // the Custom profile by default so that these limits remain in
               // place.
               control.set("custom");
            }
         }
      }

      // Show the resource limits
      if (this.hasCollection(cluster.resourceLimits)) {
         // We need to track UI elements added for resource limits so we can
         // disable them dynamically when using resource profiles.
         this.limitElements = new Array<LimitInput>();
         for (let limit of cluster.resourceLimits) {
            if (limit.type == "CPU Request" || limit.type == "Memory Request") {
               // Skip Kubernetes-specific resource requests, which we expect to
               // be managed by the ratio settings in the plugin configuration
               // file.
               continue;
            }

            let control = new ResourceControl(limit);
            control.onChange = () => {
              this.onLaunchSpecModified?.(this.getLaunchSpec());
            };
            this.limits.push(control);
            this.options.appendChild(control.make(this.uiOptions));

            // Enable/disable the limit and set its value based on the resource
            // profile, if present.
            if (this.resourceProfile && !this.resourceProfile.isCustom()) {
               control.input.input.disabled = true;
               for (const plimit of this.resourceProfile.limits()) {
                  if (limit.type == plimit.type) {
                     control.set(plimit.value);
                  }
               }
            }
            this.limitElements.push(control.input);

            // Copy resource settings from previous launch spec if applicable
            if (this.resuming()) {
               for (let l of this.input.launch_spec.resource_limits) {
                  if (l.type === limit.type) {
                     control.set(l.value);
                     break;
                  }
               }
            }
         }
      }

      if (this.hasCollection(cluster.placementConstraints)) {
         // We need to track UI elements added for constraints so we can disable
         // them dynamically when using resource profiles.
         this.constraintControls = new Array<PlacementControl>();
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
            let control = new PlacementControl(constraint, constraints[constraint]);
            control.onChange = () => {
              this.onLaunchSpecModified?.(this.getLaunchSpec());
            };
            this.constraints.push(control);
            this.options.appendChild(control.make(this.uiOptions));

            // If (and only if) a resource profile specifies this constraint,
            // disable the control.
            if (this.resourceProfile && !this.resourceProfile.isCustom()) {
               for (const pc of this.resourceProfile.constraints()) {
                  if (constraint === pc.name) {
                     control.set(pc.value);
                     control.disable();
                  }
               }
            }
            this.constraintControls.push(control);

            // Copy constraint settings from previous launch spec if applicable
            if (this.resuming()) {
               for (let p of this.input.launch_spec.placement_constraints) {
                  if (p.name === constraint) {
                     control.set(p.value);
                     break;
                  }
               }
            }
         }
      }

      if (this.hasCollection(cluster.queues)) {
         // If this cluster has queues, add them
         let control = new QueueControl(cluster.queues, cluster.defaultQueue);
         this.queue = control;

         this.queue.onChange = () => {
          this.onLaunchSpecModified?.(this.getLaunchSpec());
       };

         this.options.appendChild(control.make(this.uiOptions));

         // Enable/disable the queue and set its value based on the resource
         // profile, if present.
         if (this.resourceProfile) {
            const queue = this.resourceProfile.queue();
            if (queue)
            {
               this.queue.select.disabled = true;
               this.queue.set(queue);
            }
         }

         // Copy first queue settings from previous launch spec if applicable
         if (this.resuming() && this.hasCollection(this.input.launch_spec.queues)) {
            control.set(this.input.launch_spec.queues[0]);
         }
      }

      let defaultImage = "";
      if (workbenchObj)
         defaultImage = workbenchObj.default_image;

      // If this cluster supports containers, we will draw UI to let the user see (and possibly
      // choose) a container. However, in the special case where no known images are provided,
      // unknown images aren't allowed, and no default image is provided, there's nothing for the
      // user to see or choose from, so there's nothing to draw.
      if (cluster.supportsContainers &&
          (this.hasCollection(availableImages) || cluster.allowUnknownImages || cluster.defaultImage || defaultImage)) {
         
         if (!defaultImage && cluster.defaultImage) {
            // Use the default specified by the plugin (if any) since one was not specified by the server
            defaultImage = cluster.defaultImage;
         }

         let control = new ImageControl(
            availableImages, 
            defaultImage, 
            cluster.allowUnknownImages,
            this.input.last_used_container_images?.[cluster.name]
         );
         this.image = control;

         this.image.onChange = () => {
            this.onLaunchSpecModified?.(this.getLaunchSpec());
         };

         this.options.appendChild(control.make(this.uiOptions));

         if (this.resuming()) {
            control.set(this.input.launch_spec.container_image, cluster.allowUnknownImages);
         }
      }
   }

   /** 
    * Returns the user's choices for job launching; intended to be called when the user clicks "OK"
    * or similar. Returns the launch spec to be used, or null if the current state of the options is
    * invalid.
    */
   getLaunchSpec(): LaunchSpec {

      let spec = <LaunchSpec>{};

      // Add name
      spec.name = this.name.value;

      let selected = this.cluster.options[this.cluster.selectedIndex];
      spec.cluster = selected?.value || '';

      // Validate all resource limits, and return a null spec if invalid
      let ok = true;
      for (let limit of this.limits) {
         if (!limit.input.validateInput())
            ok = false;
      }
      if (!ok) {
         return null;
      }

      // Populate selected placement constraints
      spec.placement_constraints = new Array<PlacementConstraint>();
      for (let constraint of this.constraints) {
         let placement = constraint.constraint();
         if (placement !== null) {
            // Insert the constraint
            spec.placement_constraints.push(placement);
         }
      }

      // Populate selected resource limits
      spec.resource_limits = new Array<ResourceLimit>();
      for (let limit of this.limits) {
         let value = limit.value();
         if (value === null) {
            // No user-entered value; the user has elected not to request
            // this resource
            continue;
         }
         spec.resource_limits.push(value);
      }

      // Populate queues
      spec.queues = [];
      if (this.queue) {
         spec.queues.push(this.queue.value());
      } 

      // Populate container image
      if (this.image) {
         spec.container_image = this.image.value();

         // also add the default and all of the rest of the images
         spec.default_image = this.image.defaultImage;
         spec.container_images = this.image.images.map(img => img.image);
      } else {
         spec.container_image = "";
         spec.default_image = "";
         spec.container_images = [""];
      }

       // Populate the AWS Role ARN, if present
       const isAwsRoleNone = this.awsRole?.value ? this.awsRole.value === "None" : true;
       if (this.awsRole && !isAwsRoleNone) {
         spec.aws_role = this.awsRole.value;
       }

      const workbench = this.input.workbenches[this.workbench.selectedIndex];
      const workbenchValid = !![ 'VS Code', 'RStudio' ].find(wb => wb === workbench);
      // Populate the Databricks instance URL, if present
      if (workbenchValid && this.databricksInstance && !this.databricksInstance.isNone()) {
         spec.databricks_instance = this.databricksInstance.instance().url;
      }

      // Populate the Snowflake account, if present
      if (workbenchValid && this.snowflakeAccount && !this.snowflakeAccount.isNone()) {
         spec.snowflake_account = this.snowflakeAccount.account().accountId;
         spec.snowflake_role = this.snowflakeAccount.account().role;
      }

      // Handle resource profiles and their interaction with limits.
      if (this.resourceProfile) {
         spec.resource_profile = this.resourceProfile.profile();
         if (!this.resourceProfile.isCustom()) {
            // Erase any limits that we're storing. This is most likely to arise
            // when the user switches to the 'custom' profile, enters limits,
            // but then goes back to a non-custom profile before submission.
            spec.resource_limits = new Array<ResourceLimit>();
         }
      }

      return spec;
   }

   /*
    * Gets the workbench that the user has selected
    */
   getWorkbench(): string {
      return this.workbench.value;
   }

   /**
    * Update the job name
    */
   setJobName(name: string ): void {
      this.name.value = name;
   }

   /**
    * Get the job name
    */
   getJobName(): string {
      return this.name.value;
   }

   resuming(): boolean {
      return typeof(this.input.launch_spec) !== "undefined" &&
             this.input.launch_spec !== null;
   }

   options: HTMLElement;
   workbench: HTMLSelectElement;
   cluster: HTMLSelectElement;
   awsRole: HTMLSelectElement;
   databricksInstance: DatabricksInstanceControl;
   snowflakeAccount: SnowflakeAccountControl;
   name: HTMLInputElement;
   limits: Array<ResourceControl>;
   constraints: Array<PlacementControl>;
   queue: QueueControl;
   image: ImageControl;
   info: InfoResult;
   availableClusters: Array<Cluster>;
   resourceProfile: ResourceProfileControl;
   limitElements: Array<LimitInput>;
   constraintControls: Array<PlacementControl>;
}

function launcherUi(host: HTMLElement, rpcUrlPrefix: string | (() => Promise<string>), input: LaunchInput, uiOptions?: LauncherUIOptions) {
   let ui = new LauncherUI(host, rpcUrlPrefix, input, uiOptions);
   ui.initialize();
   return ui;
}

