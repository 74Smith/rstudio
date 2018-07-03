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
    value: string;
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
    placementConstraints: Array<PlacementConstraint>;
    queues: Array<any>;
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
        clusterLabel.className = "col-sm-2 control-label";
        clusterGroup.appendChild(clusterLabel);

        // Create a select box listing each cluster
        let clusterHost = document.createElement('div');
        clusterHost.className = "col-sm-10";
        this.cluster = document.createElement('select');
        this.cluster.className = "form-control";
        for (let cluster of info.clusters) {
            let option = <HTMLOptionElement> document.createElement('option');
            option.value = cluster.name;
            option.text = cluster.name;
            this.cluster.add(option);
        }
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
    showClusterOptions(cluster: number): void {
        // Clear any previous options
        this.options.innerHTML = "";
        
        // Add legend 
        let legend = document.createElement('legend');
        legend.innerText = 'Options';
        this.options.appendChild(legend);

        // Show the resource limits
        for (let limit of this.info.clusters[cluster].resourceLimits) {
            let limitGroup = document.createElement('div');
            limitGroup.className = "form-group";

            let description = "";
            let units = "";
            switch(limit.type) {
                case "cpuCount":
                    description = "CPUs";
                    units = "CPUs";
                    break;
                case "cpuTime":
                    description = "CPU Time";
                    break;
                case "memory":
                    description = "Memory";
                    units = "MB";
                    break;
                case "memorySwap":
                    description = "Swap";
                    units = "MB";
            }

            // Create the label for the limit
            let resourceLabel = document.createElement('label');
            resourceLabel.className = "col-sm-2 control-label";
            resourceLabel.innerText = description;
            limitGroup.appendChild(resourceLabel);
            
            let inputGroup = document.createElement('div');
            inputGroup.className = "input-group col-sm-5";

            // Add the control itself
            let resourceInput = document.createElement('input');
            resourceInput.type = "text";
            resourceInput.className = "form-control";
            inputGroup.appendChild(resourceInput);

            // Add the units if we have them
            if (units !== "")
            {
                let resourceUnits = document.createElement('div');
                resourceUnits.innerText = units;
                resourceUnits.className = "input-group-addon";
                inputGroup.appendChild(resourceUnits);
            }

            limitGroup.appendChild(inputGroup);
            this.options.appendChild(limitGroup);
        }
    }

    /** 
     * Returns the user's choices for job launching; intended to be called when
     * the user clicks "OK" or similar.
     */
    getLaunchSpec(): LaunchSpec {
        let spec = <LaunchSpec>{};
        let selected = <HTMLOptionElement>this.cluster.children[this.cluster.selectedIndex];
        spec.cluster = selected.value;
        return spec;
    }

    host: HTMLElement;
    options: HTMLElement;
    cluster: HTMLSelectElement;
    info: InfoResult;
}

function launcherUi(host: HTMLElement) {
    let ui = new LauncherUI(host);
    ui.initialize();
    return ui;
}

