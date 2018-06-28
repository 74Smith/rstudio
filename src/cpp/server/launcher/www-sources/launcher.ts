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

interface Cluster {
    name: string;
    placementConstraints: Array<PlacementConstraint>;
    queues: Array<any>;
    resourceLimits: Array<any>;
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
        // Clean up the loading UI
        this.host.innerHTML = "";

        // Create the label for the cluster select box
        let clusterLabel = document.createElement('span');
        clusterLabel.innerText = "Cluster:";
        this.host.appendChild(clusterLabel);

        // Create a select box listing each cluster
        this.cluster = document.createElement('select');
        for (let cluster of info.clusters) {
            let option = <HTMLOptionElement> document.createElement('option');
            option.value = cluster.name;
            option.text = cluster.name;
            this.cluster.add(option);
        }
        this.host.appendChild(this.cluster);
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
    cluster: HTMLSelectElement;
}

function launcherUi(host: HTMLElement) {
    let ui = new LauncherUI(host);
    ui.initialize();
    return ui;
}

