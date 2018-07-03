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
var LauncherUI = /** @class */ (function () {
    function LauncherUI(host) {
        this.host = host;
    }
    /**
     * Initialize the launcher UI by loading the cluster information from the
     * server.
     */
    LauncherUI.prototype.initialize = function () {
        var _this = this;
        // Indicate that we're waiting for the server to return info (also
        // clears out any previous copy of the launcher UI from the host
        // element)
        this.host.innerText = "Loading...";
        // Request cluster information from the server
        var xhr = new XMLHttpRequest();
        xhr.open('get', 'spawner_rpc/get_info');
        xhr.onload = function (evt) {
            try {
                var info = JSON.parse(xhr.responseText);
                _this.renderUI(info);
            }
            catch (e) {
                _this.host.innerText = "Failed to parse result: " + xhr.responseText;
            }
        };
        xhr.onerror = function (evt) {
            _this.host.innerText = xhr.statusText;
        };
        xhr.send();
    };
    /**
     * Given information about the available clusters, creates the HTML
     * elements for interactively configuring a job.
     * @param info Cluster information as returned from the get_info endpoint.
     */
    LauncherUI.prototype.renderUI = function (info) {
        this.info = info;
        // Clean up the loading UI
        this.host.innerHTML = "";
        var form = document.createElement('form');
        form.className = "form-horizontal";
        var clusterGroup = document.createElement('div');
        clusterGroup.className = "form-group";
        // Create the label for the cluster select box
        var clusterLabel = document.createElement('label');
        clusterLabel.innerText = "Cluster";
        clusterLabel.className = "col-sm-2 control-label";
        clusterGroup.appendChild(clusterLabel);
        // Create a select box listing each cluster
        var clusterHost = document.createElement('div');
        clusterHost.className = "col-sm-10";
        this.cluster = document.createElement('select');
        this.cluster.className = "form-control";
        for (var _i = 0, _a = info.clusters; _i < _a.length; _i++) {
            var cluster = _a[_i];
            var option = document.createElement('option');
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
    };
    /**
     * Redraws the cluster-specific options.
     */
    LauncherUI.prototype.showClusterOptions = function (cluster) {
        // Clear any previous options
        this.options.innerHTML = "";
        // Add legend 
        var legend = document.createElement('legend');
        legend.innerText = 'Options';
        this.options.appendChild(legend);
        // Show the resource limits
        for (var _i = 0, _a = this.info.clusters[cluster].resourceLimits; _i < _a.length; _i++) {
            var limit = _a[_i];
            var limitGroup = document.createElement('div');
            limitGroup.className = "form-group";
            var description = "";
            var units = "";
            switch (limit.type) {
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
            var resourceLabel = document.createElement('label');
            resourceLabel.className = "col-sm-2 control-label";
            resourceLabel.innerText = description;
            limitGroup.appendChild(resourceLabel);
            var inputGroup = document.createElement('div');
            inputGroup.className = "input-group col-sm-5";
            // Add the control itself
            var resourceInput = document.createElement('input');
            resourceInput.type = "text";
            resourceInput.className = "form-control";
            inputGroup.appendChild(resourceInput);
            // Add the units if we have them
            if (units !== "") {
                var resourceUnits = document.createElement('div');
                resourceUnits.innerText = units;
                resourceUnits.className = "input-group-addon";
                inputGroup.appendChild(resourceUnits);
            }
            limitGroup.appendChild(inputGroup);
            this.options.appendChild(limitGroup);
        }
    };
    /**
     * Returns the user's choices for job launching; intended to be called when
     * the user clicks "OK" or similar.
     */
    LauncherUI.prototype.getLaunchSpec = function () {
        var spec = {};
        var selected = this.cluster.children[this.cluster.selectedIndex];
        spec.cluster = selected.value;
        return spec;
    };
    return LauncherUI;
}());
function launcherUi(host) {
    var ui = new LauncherUI(host);
    ui.initialize();
    return ui;
}
