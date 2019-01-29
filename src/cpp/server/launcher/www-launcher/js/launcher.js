class LauncherControl {
    make(options) {
        this.uiOptions = options;
        this.formControl = new LabeledFormControl(options, this.label());
        let col = document.createElement('div');
        col.className = "col-sm-6";
        let group = document.createElement('div');
        group.className = "input-group";
        col.appendChild(group);
        this.formControl.addControl(col);
        this.create(col, group);
        return this.formControl.host;
    }
}
class ImageControl extends LauncherControl {
    constructor(images, defaultImage, allowUnknown) {
        super();
        this.images = images;
        this.defaultImage = defaultImage;
        this.allowUnknown = allowUnknown;
    }
    create(column, group) {
        this.group = group;
        if (this.images && this.images.length > 0) {
            this.buildSelect();
        }
        else if (this.allowUnknown) {
            this.buildInput();
        }
        else if (this.defaultImage) {
            this.buildFixed();
        }
    }
    buildSelect() {
        this.clear();
        this.select = document.createElement('select');
        this.select.className = this.uiOptions.select_class;
        if (!this.defaultImage) {
            let def = document.createElement('option');
            def.value = "";
            def.text = "Default";
            this.select.add(def);
        }
        for (let val of this.images) {
            let option = document.createElement('option');
            option.value = val;
            option.text = val;
            if (val === this.defaultImage) {
                option.selected = true;
                option.text += " (default)";
            }
            this.select.add(option);
        }
        if (this.allowUnknown) {
            let other = document.createElement('option');
            other.value = "other";
            other.text = "Other...";
            this.select.add(other);
            this.select.addEventListener('change', evt => {
                if (this.select.selectedIndex === this.select.options.length - 1) {
                    this.buildInput();
                }
            });
        }
        this.group.appendChild(this.select);
    }
    buildInput() {
        this.clear();
        this.input = document.createElement('input');
        this.input.type = "text";
        this.input.className = this.uiOptions.textbox_class;
        this.group.appendChild(this.input);
        if (this.images && this.images.length > 0) {
            let more = document.createElement('a');
            more.className = this.uiOptions.link_label_class;
            more.innerText = "Show list";
            more.addEventListener('click', evt => {
                this.buildSelect();
            });
            this.group.appendChild(more);
        }
        else {
            if (this.defaultImage) {
                this.input.placeholder = this.defaultImage;
            }
            else {
                this.input.placeholder = "Default";
            }
        }
    }
    buildFixed() {
        let fixed = document.createElement('p');
        if (this.defaultImage) {
            this.fixed = this.defaultImage;
            fixed.innerText = this.defaultImage;
        }
        else {
            this.fixed = "";
            fixed.innerText = "Default";
        }
        this.group.appendChild(fixed);
    }
    value() {
        if (this.select)
            return this.select.options[this.select.selectedIndex].value;
        else if (this.input) {
            if (this.input.value.length == 0 &&
                this.input.placeholder.length != 0) {
                return this.input.placeholder;
            }
            return this.input.value.trim();
        }
        else if (this.fixed)
            return this.fixed;
        return "";
    }
    set(value) {
        if (this.select !== null) {
            for (let i = 0; i < this.select.options.length; i++) {
                if (this.select.options[i].value === value) {
                    this.select.selectedIndex = i;
                    break;
                }
            }
        }
        else if (this.input !== null) {
            this.input.value = value;
        }
    }
    label() {
        return "Image";
    }
    clear() {
        this.group.innerHTML = "";
        this.select = null;
        this.input = null;
    }
}
var ShowClusterType;
(function (ShowClusterType) {
    ShowClusterType["All"] = "all";
    ShowClusterType["Interactive"] = "interactive";
    ShowClusterType["NonInteractive"] = "non-interactive";
})(ShowClusterType || (ShowClusterType = {}));
class LimitInput {
    constructor(input, hint, uiOptions, limit, units) {
        this.input = input;
        this.hint = hint;
        this.uiOptions = uiOptions;
        this.limit = limit;
        this.units = units;
        if (typeof this.limit.defaultValue === "string") {
            this.input.value = this.formatNumber(this.limit.defaultValue);
            this.input.placeholder = this.formatNumber(this.limit.defaultValue) + " " + units;
        }
        else {
            this.input.placeholder = "Default";
        }
        this.input.addEventListener("blur", evt => {
            this.validateInput();
        });
        this.clearHint();
    }
    formatNumber(num) {
        let regexp = new RegExp("\.0+$", "m");
        return num.replace(regexp, ".0");
    }
    clearHint() {
        this.input.className = this.uiOptions.textbox_class;
        this.hint.className = this.uiOptions.input_hint_class;
        if (typeof this.limit.maxValue === "string") {
            this.hint.innerText = "Maximum " + this.formatNumber(this.limit.maxValue) + " " + this.units;
        }
        else {
            this.hint.style.display = "none";
        }
    }
    showError(error) {
        this.input.className = this.uiOptions.textbox_error_class;
        this.hint.className = this.uiOptions.input_hint_error_class;
        this.hint.style.display = "";
        this.hint.innerText = error;
    }
    validateInput() {
        let value = this.input.value.trim();
        if (value === "") {
            this.clearHint();
            return true;
        }
        let num = parseFloat(value);
        if (isNaN(num)) {
            this.showError("Enter a number.");
            return false;
        }
        if (num <= 0) {
            this.showError("Enter a number greater than 0.");
            return false;
        }
        if (typeof this.limit.maxValue === "string") {
            let max = parseFloat(this.limit.maxValue);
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
    set(value) {
        this.input.value = value;
    }
}
class QueueControl extends LauncherControl {
    constructor(queues) {
        super();
        this.queues = queues;
    }
    create(column, group) {
        this.select = document.createElement('select');
        this.select.className = this.uiOptions.select_class;
        for (let val of this.queues) {
            let option = document.createElement('option');
            option.value = val;
            option.text = val;
            this.select.add(option);
        }
        group.appendChild(this.select);
    }
    value() {
        return this.select.options[this.select.selectedIndex].value;
    }
    set(value) {
        for (let i = 0; i < this.select.options.length; i++) {
            if (this.select.options[i].value === value) {
                this.select.selectedIndex = i;
                break;
            }
        }
    }
    label() {
        return "Queue";
    }
}
class PlacementControl extends LauncherControl {
    constructor(name, values) {
        super();
        this.name = name;
        this.values = values;
        this.select = null;
        this.input = null;
    }
    label() {
        return this.name.substr(0, 1).toUpperCase() + this.name.substr(1);
    }
    create(column, group) {
        if (this.values.length > 0) {
            let select = document.createElement('select');
            select.className = this.uiOptions.select_class;
            let defaultVal = document.createElement('option');
            defaultVal.value = "";
            defaultVal.text = "Default";
            select.add(defaultVal);
            for (let val of this.values) {
                let option = document.createElement('option');
                option.value = val;
                option.text = val;
                select.add(option);
            }
            this.select = select;
            group.appendChild(select);
        }
        else {
            this.input = document.createElement('input');
            this.input.type = "text";
            this.input.className = this.uiOptions.textbox_class;
            group.appendChild(this.input);
        }
    }
    constraint() {
        let val = "";
        if (this.input !== null)
            val = this.input.value.trim();
        else if (this.select !== null)
            val = this.select.options[this.select.selectedIndex].value;
        if (val === "")
            return null;
        return {
            name: this.name,
            value: val
        };
    }
    set(value) {
        if (this.input !== null) {
            this.input.value = value;
        }
        else if (this.select !== null) {
            for (let i = 0; i < this.select.options.length; i++) {
                if (this.select.options[i].value === value) {
                    this.select.selectedIndex = i;
                    break;
                }
            }
        }
    }
}
class ResourceControl extends LauncherControl {
    constructor(limit) {
        super();
        this.limit = limit;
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
    label() {
        let description = "";
        switch (this.limit.type) {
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
        return description;
    }
    create(column, group) {
        let units = this.resourceUnits(this.limit.type);
        let controlParent = group;
        let groupTable;
        let groupTableRow;
        if (this.uiOptions.table_layout) {
            groupTable = document.createElement('table');
            groupTable.style.setProperty("cellspacing", "0");
            groupTable.style.setProperty("cellpadding", "0");
            groupTableRow = groupTable.createTBody().insertRow();
            controlParent = groupTableRow.insertCell();
        }
        let input = document.createElement('input');
        input.type = "text";
        input.className = this.uiOptions.textbox_class;
        controlParent.appendChild(input);
        if (units !== "") {
            if (this.uiOptions.table_layout) {
                controlParent = groupTableRow.insertCell();
            }
            let unitLabel = document.createElement('div');
            unitLabel.innerText = units;
            unitLabel.className = this.uiOptions.input_addon_class;
            controlParent.appendChild(unitLabel);
        }
        if (this.uiOptions.table_layout) {
            group.appendChild(groupTable);
        }
        let hint = document.createElement('small');
        column.appendChild(hint);
        this.input = new LimitInput(input, hint, this.uiOptions, this.limit, units);
    }
    value() {
        if (this.input.value() === "") {
            return null;
        }
        return {
            type: this.limit.type,
            value: this.input.value()
        };
    }
    set(value) {
        this.input.set(value);
    }
}
class LabeledFormControl {
    constructor(uiOptions, labelText) {
        this.uiOptions = uiOptions;
        this.host = document.createElement('div');
        this.host.className = uiOptions.form_group_class;
        this.controlParent = this.host;
        let label = document.createElement('label');
        label.innerText = labelText;
        label.className = uiOptions.label_class;
        label.style.wordWrap = "break-word";
        if (uiOptions.table_layout) {
            this.groupTable = document.createElement('table');
            this.groupTable.style.setProperty("cellspacing", "0");
            this.groupTable.style.setProperty("cellpadding", "0");
            this.row = this.groupTable.createTBody().insertRow();
            this.controlParent = this.row.insertCell();
        }
        this.controlParent.appendChild(label);
    }
    addControl(controlElement) {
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
        this.controlParent = null;
    }
}
class LauncherUI {
    constructor(host, rpcUrlPrefix, input, uiOptions) {
        this.host = host;
        this.rpcUrlPrefix = rpcUrlPrefix;
        this.input = input;
        this.uiOptions = uiOptions;
    }
    initialize() {
        this.host.innerText = "Loading...";
        if (this.uiOptions == undefined) {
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
                textbox_error_class: "form-control input-error"
            };
        }
        const metas = document.getElementsByTagName("meta");
        let csrfToken = "";
        for (let i = 0; i < metas.length; i++) {
            if (metas[i].getAttribute("name") === "csrf-token") {
                const val = metas[i].getAttribute("content");
                if (val != null) {
                    csrfToken = val;
                }
            }
        }
        const xhr = new XMLHttpRequest();
        xhr.open('post', this.rpcUrlPrefix + '/job_launcher_rpc/get_info');
        xhr.setRequestHeader('Content-Type', 'application/json');
        xhr.setRequestHeader('X-CSRF-Token', csrfToken);
        xhr.onload = evt => {
            let result = null;
            try {
                result = JSON.parse(xhr.responseText);
            }
            catch (e) {
                this.host.innerText = "Failed to parse result: " + xhr.responseText;
                return;
            }
            if (result.hasOwnProperty("error")) {
                console.log("Failed to execute job_launcher_rpc/get_info");
                console.log(result);
                this.renderError(result.error);
                return;
            }
            try {
                this.renderUI(result, this.uiOptions);
            }
            catch (e) {
                this.host.innerText = "Failed to render UI from server result: " + xhr.responseText;
            }
        };
        xhr.onerror = evt => {
            this.host.innerText = xhr.statusText;
        };
        xhr.send(JSON.stringify({ method: "get_info" }));
    }
    renderError(error) {
        this.host.innerHTML = "";
        let bar = document.createElement('div');
        bar.className = "alert alert-danger";
        bar.innerText = "Error " + error.code + ": " + error.message;
        this.host.appendChild(bar);
        let msg = document.createElement('p');
        msg.innerText = error.error.category + " error " + error.error.code + ": " +
            error.error.message;
        this.host.appendChild(msg);
    }
    renderUI(info, uiOptions) {
        switch (this.input.show_clusters) {
            case ShowClusterType.Interactive:
                info.clusters = info.clusters.filter(function (item, index) { return item.supports_interactive_sessions; });
                break;
            case ShowClusterType.NonInteractive:
                info.clusters = info.clusters.filter(function (item, index) { return item.supports_adhoc_jobs; });
                break;
            case ShowClusterType.All:
            default:
                break;
        }
        this.info = info;
        this.host.innerHTML = "";
        let form = document.createElement('form');
        form.className = "form-horizontal";
        let nameControl = new LabeledFormControl(this.uiOptions, uiOptions.job_name_label);
        let nameHost = document.createElement('div');
        nameHost.className = "col-sm-6 input-group";
        let nameInput = document.createElement('input');
        nameInput.type = "text";
        nameInput.value = this.input.default_name;
        nameInput.placeholder = uiOptions.job_name_placeholder;
        nameInput.maxLength = 30;
        nameInput.className = this.uiOptions.textbox_class;
        nameHost.appendChild(nameInput);
        this.name = nameInput;
        nameControl.addControl(nameHost);
        form.appendChild(nameControl.host);
        let clusterControl = new LabeledFormControl(this.uiOptions, "Cluster");
        let clusterHost = document.createElement('div');
        clusterHost.className = "col-sm-6 input-group";
        this.cluster = document.createElement('select');
        this.cluster.className = this.uiOptions.select_class;
        for (let cluster of info.clusters) {
            let option = document.createElement('option');
            option.value = cluster.name;
            option.text = cluster.name;
            if (this.resuming()) {
                if (cluster.name === this.input.launch_spec.cluster) {
                    option.selected = true;
                }
            }
            else {
                if (cluster.name === info.default_cluster) {
                    option.selected = true;
                }
            }
            this.cluster.add(option);
        }
        this.cluster.addEventListener("change", (evt) => {
            this.showClusterOptions(this.cluster.selectedIndex);
        });
        clusterHost.appendChild(this.cluster);
        clusterControl.addControl(clusterHost);
        form.appendChild(clusterControl.host);
        this.options = document.createElement('fieldset');
        if (uiOptions.fieldset_class.length > 0)
            this.options.className = this.uiOptions.fieldset_class;
        form.appendChild(this.options);
        this.host.appendChild(form);
        this.showClusterOptions(this.cluster.selectedIndex);
    }
    hasCollection(collection) {
        return typeof collection !== "undefined" &&
            collection !== null &&
            collection.length > 0;
    }
    showClusterOptions(index) {
        this.options.innerHTML = "";
        this.image = null;
        this.limits = new Array();
        this.constraints = new Array();
        let cluster = this.info.clusters[index];
        if (!this.hasCollection(cluster.resourceLimits) &&
            !this.hasCollection(cluster.placementConstraints) &&
            !this.hasCollection(cluster.queues) &&
            !this.hasCollection(cluster.images)) {
            return;
        }
        if (this.uiOptions.show_legend) {
            let legend = document.createElement('legend');
            legend.innerText = 'Options';
            legend.className = 'options';
            this.options.appendChild(legend);
        }
        if (this.hasCollection(cluster.resourceLimits)) {
            for (let limit of cluster.resourceLimits) {
                let control = new ResourceControl(limit);
                this.limits.push(control);
                this.options.appendChild(control.make(this.uiOptions));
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
                let control = new PlacementControl(constraint, constraints[constraint]);
                this.constraints.push(control);
                this.options.appendChild(control.make(this.uiOptions));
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
            let control = new QueueControl(cluster.queues);
            this.queue = control;
            this.options.appendChild(control.make(this.uiOptions));
            if (this.resuming() && this.hasCollection(this.input.launch_spec.queues)) {
                control.set(this.input.launch_spec.queues[0]);
            }
        }
        if (cluster.supportsContainers &&
            (this.hasCollection(cluster.images) || cluster.allowUnknownImages || cluster.defaultImage || this.info.default_image)) {
            let defaultImage = "";
            if (this.info.default_image) {
                defaultImage = this.info.default_image;
            }
            else if (cluster.defaultImage) {
                defaultImage = cluster.defaultImage;
            }
            let control = new ImageControl(cluster.images, defaultImage, cluster.allowUnknownImages);
            this.image = control;
            this.options.appendChild(control.make(this.uiOptions));
            if (this.resuming()) {
                control.set(this.input.launch_spec.container_image);
            }
        }
    }
    getLaunchSpec() {
        let spec = {};
        spec.name = this.name.value;
        let selected = this.cluster.options[this.cluster.selectedIndex];
        spec.cluster = selected.value;
        let ok = true;
        for (let limit of this.limits) {
            if (!limit.input.validateInput())
                ok = false;
        }
        if (!ok) {
            return null;
        }
        spec.placement_constraints = new Array();
        for (let constraint of this.constraints) {
            let placement = constraint.constraint();
            if (placement !== null) {
                spec.placement_constraints.push(placement);
            }
        }
        spec.resource_limits = new Array();
        for (let limit of this.limits) {
            let value = limit.value();
            if (value === null) {
                continue;
            }
            spec.resource_limits.push(value);
        }
        spec.queues = [];
        if (this.queue) {
            spec.queues.push(this.queue.value());
        }
        if (this.image) {
            spec.container_image = this.image.value();
        }
        else {
            spec.container_image = "";
        }
        return spec;
    }
    setJobName(name) {
        this.name.value = name;
    }
    getJobName() {
        return this.name.value;
    }
    resuming() {
        return typeof (this.input.launch_spec) !== "undefined" &&
            this.input.launch_spec !== null;
    }
}
function launcherUi(host, rpcUrlPrefix, input, uiOptions) {
    let ui = new LauncherUI(host, rpcUrlPrefix, input, uiOptions);
    ui.initialize();
    return ui;
}
