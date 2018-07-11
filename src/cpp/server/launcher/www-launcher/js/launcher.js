class LimitInput {
    constructor(input, hint, limit, units) {
        this.input = input;
        this.hint = hint;
        this.limit = limit;
        this.units = units;
        this.input.addEventListener("blur", evt => {
            this.validateInput();
        });
        this.clearHint();
    }
    clearHint() {
        this.input.className = "form-control";
        this.hint.className = "form-text text-muted";
        if (typeof this.limit.maxValue === "string") {
            this.hint.innerText = "Maximum " + this.limit.maxValue + " " + this.units;
        }
        else {
            this.hint.style.display = "none";
        }
    }
    showError(error) {
        this.input.className = "form-control input-error";
        this.hint.className = "form-text text-muted input-error";
        this.hint.style.display = "";
        this.hint.innerText = error;
    }
    validateInput() {
        let value = this.input.value.trim();
        if (value === "") {
            this.clearHint();
            return true;
        }
        let num = parseInt(value);
        if (isNaN(num)) {
            this.showError("Enter a number.");
            return false;
        }
        if (num <= 0) {
            this.showError("Enter a number greater than 0.");
            return false;
        }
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
    resourceLimit() {
        return this.limit;
    }
    value() {
        return this.input.value.trim();
    }
}
class LauncherUI {
    constructor(host) {
        this.host = host;
    }
    initialize() {
        this.host.innerText = "Loading...";
        const xhr = new XMLHttpRequest();
        xhr.open('get', 'spawner_rpc/get_info');
        xhr.onload = evt => {
            try {
                let info = JSON.parse(xhr.responseText);
                this.renderUI(info);
            }
            catch (e) {
                this.host.innerText = "Failed to parse result: " + xhr.responseText;
            }
        };
        xhr.onerror = evt => {
            this.host.innerText = xhr.statusText;
        };
        xhr.send();
    }
    resourceUnits(limitType) {
        let units = "";
        switch (limitType) {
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
    renderUI(info) {
        this.info = info;
        this.host.innerHTML = "";
        var form = document.createElement('form');
        form.className = "form-horizontal";
        let clusterGroup = document.createElement('div');
        clusterGroup.className = "form-group";
        let clusterLabel = document.createElement('label');
        clusterLabel.innerText = "Cluster";
        clusterLabel.className = "col-sm-3 control-label";
        clusterGroup.appendChild(clusterLabel);
        let clusterHost = document.createElement('div');
        clusterHost.className = "col-sm-6 input-group";
        this.cluster = document.createElement('select');
        this.cluster.className = "form-control";
        for (let cluster of info.clusters) {
            let option = document.createElement('option');
            option.value = cluster.name;
            option.text = cluster.name;
            this.cluster.add(option);
        }
        this.cluster.addEventListener("select", (evt) => {
            this.showClusterOptions(this.cluster.selectedIndex);
        });
        clusterHost.appendChild(this.cluster);
        clusterGroup.appendChild(clusterHost);
        form.appendChild(clusterGroup);
        this.options = document.createElement('fieldset');
        form.appendChild(this.options);
        this.host.appendChild(form);
        this.showClusterOptions(this.cluster.selectedIndex);
    }
    showClusterOptions(index) {
        this.options.innerHTML = "";
        this.limits = new Array();
        this.constraints = new Array();
        let cluster = this.info.clusters[index];
        if (cluster.resourceLimits.length === 0 &&
            cluster.placementConstraints.length === 0 &&
            cluster.queues.length === 0) {
            return;
        }
        let legend = document.createElement('legend');
        legend.innerText = 'Options';
        legend.className = 'options';
        this.options.appendChild(legend);
        for (let limit of cluster.resourceLimits) {
            let limitGroup = document.createElement('div');
            limitGroup.className = "form-group";
            let description = "";
            let units = this.resourceUnits(limit.type);
            switch (limit.type) {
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
            let resourceLabel = document.createElement('label');
            resourceLabel.className = "col-sm-3 control-label";
            resourceLabel.innerText = description;
            limitGroup.appendChild(resourceLabel);
            let inputCol = document.createElement('div');
            inputCol.className = "col-sm-6";
            let inputGroup = document.createElement('div');
            inputGroup.className = "input-group";
            let resourceInput = document.createElement('input');
            resourceInput.type = "text";
            resourceInput.className = "form-control";
            inputGroup.appendChild(resourceInput);
            if (typeof limit.defaultValue === "string") {
                resourceInput.value = limit.defaultValue;
                resourceInput.placeholder = limit.defaultValue + " " + units;
            }
            else {
                resourceInput.placeholder = "Default";
            }
            if (units !== "") {
                let resourceUnits = document.createElement('div');
                resourceUnits.innerText = units;
                resourceUnits.className = "input-group-addon";
                inputGroup.appendChild(resourceUnits);
            }
            inputCol.appendChild(inputGroup);
            let hint = document.createElement('small');
            inputCol.appendChild(hint);
            this.limits.push(new LimitInput(resourceInput, hint, limit, units));
            limitGroup.appendChild(inputCol);
            this.options.appendChild(limitGroup);
        }
        let constraints = {};
        for (let constraint of cluster.placementConstraints) {
            if (typeof constraints[constraint.name] === "undefined") {
                constraints[constraint.name] = new Array();
            }
            if (typeof constraint.value === "string") {
                constraints[constraint.name].push(constraint.value);
            }
        }
        for (let constraint in constraints) {
            let constraintGroup = document.createElement('div');
            constraintGroup.className = "form-group";
            let constraintLabel = document.createElement('label');
            constraintLabel.className = "col-sm-3 control-label";
            constraintLabel.innerText =
                constraint.substr(0, 1).toUpperCase() + constraint.substr(1);
            constraintGroup.appendChild(constraintLabel);
            let constraintCol = document.createElement('div');
            constraintCol.className = "col-sm-6";
            let constraintHost = document.createElement('div');
            constraintHost.className = "input-group";
            let constraintValue = null;
            if (constraints[constraint].length > 0) {
                let constraintSelect = document.createElement('select');
                constraintSelect.className = "form-control";
                let defaultVal = document.createElement('option');
                defaultVal.value = "";
                defaultVal.text = "Default";
                constraintSelect.add(defaultVal);
                for (let val of constraints[constraint]) {
                    let option = document.createElement('option');
                    option.value = val;
                    option.text = val;
                    constraintSelect.add(option);
                }
                constraintValue = constraintSelect;
            }
            else {
                let constraintInput = document.createElement('input');
                constraintInput.type = "text";
                constraintInput.className = "form-control";
                constraintValue = constraintInput;
            }
            constraintValue.setAttribute("data-name", constraint);
            this.constraints.push(constraintValue);
            constraintHost.appendChild(constraintValue);
            constraintCol.appendChild(constraintHost);
            constraintGroup.appendChild(constraintCol);
            this.options.appendChild(constraintGroup);
        }
    }
    getLaunchSpec() {
        let spec = {};
        let selected = this.cluster.options[this.cluster.selectedIndex];
        spec.cluster = selected.value;
        let ok = true;
        for (let limit of this.limits) {
            if (!limit.validateInput())
                ok = false;
        }
        if (!ok) {
            return null;
        }
        spec.placement_constraints = new Array();
        for (let constraint of this.constraints) {
            if (constraint.tagName === "select") {
                let constraintSelect = constraint;
                if (constraintSelect.selectedIndex === 0) {
                    continue;
                }
                spec.placement_constraints.push({
                    name: constraintSelect.getAttribute("data-name"),
                    value: constraintSelect.options[constraintSelect.selectedIndex].value
                });
            }
            else {
                let constraintInput = constraint;
                if (constraintInput.value === "") {
                    continue;
                }
                spec.placement_constraints.push({
                    name: constraintInput.getAttribute("data-name"),
                    value: constraintInput.value
                });
            }
        }
        spec.resource_limits = new Array();
        for (let limit of this.limits) {
            if (limit.value() === "") {
                continue;
            }
            spec.resource_limits.push({
                type: limit.resourceLimit().type,
                value: limit.value()
            });
        }
        spec.queue = "";
        spec.container_image = "";
        return spec;
    }
}
function launcherUi(host) {
    let ui = new LauncherUI(host);
    ui.initialize();
    return ui;
}
