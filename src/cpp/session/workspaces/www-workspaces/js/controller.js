var __extends = (this && this.__extends) || (function () {
    var extendStatics = Object.setPrototypeOf ||
        ({ __proto__: [] } instanceof Array && function (d, b) { d.__proto__ = b; }) ||
        function (d, b) { for (var p in b) if (b.hasOwnProperty(p)) d[p] = b[p]; };
    return function (d, b) {
        extendStatics(d, b);
        function __() { this.constructor = d; }
        d.prototype = b === null ? Object.create(b) : (__.prototype = b.prototype, new __());
    };
})();
var LimitInput = (function () {
    function LimitInput(input, hint, limit, units) {
        var _this = this;
        this.input = input;
        this.hint = hint;
        this.limit = limit;
        this.units = units;
        if (typeof this.limit.defaultValue === "string") {
            this.input.value = this.formatNumber(this.limit.defaultValue);
            this.input.placeholder = this.formatNumber(this.limit.defaultValue) + " " + units;
        }
        else {
            this.input.placeholder = "Default";
        }
        this.input.addEventListener("blur", function (evt) {
            _this.validateInput();
        });
        this.clearHint();
    }
    LimitInput.prototype.formatNumber = function (num) {
        var regexp = new RegExp("\.0+$", "m");
        return num.replace(regexp, ".0");
    };
    LimitInput.prototype.clearHint = function () {
        this.input.className = "form-control";
        this.hint.className = "form-text text-muted";
        if (typeof this.limit.maxValue === "string") {
            this.hint.innerText = "Maximum " + this.formatNumber(this.limit.maxValue) + " " + this.units;
        }
        else {
            this.hint.style.display = "none";
        }
    };
    LimitInput.prototype.showError = function (error) {
        this.input.className = "form-control input-error";
        this.hint.className = "form-text text-muted input-error";
        this.hint.style.display = "";
        this.hint.innerText = error;
    };
    LimitInput.prototype.validateInput = function () {
        var value = this.input.value.trim();
        if (value === "") {
            this.clearHint();
            return true;
        }
        var num = parseFloat(value);
        if (isNaN(num)) {
            this.showError("Enter a number.");
            return false;
        }
        if (num <= 0) {
            this.showError("Enter a number greater than 0.");
            return false;
        }
        if (typeof this.limit.maxValue === "string") {
            var max = parseFloat(this.limit.maxValue);
            if (!isNaN(max) && num > max) {
                this.showError("Enter a maximum of " + max + " " + this.units);
                return false;
            }
        }
        this.clearHint();
        return true;
    };
    LimitInput.prototype.resourceLimit = function () {
        return this.limit;
    };
    LimitInput.prototype.value = function () {
        return this.input.value.trim();
    };
    LimitInput.prototype.set = function (value) {
        this.input.value = value;
    };
    return LimitInput;
}());
var LauncherControl = (function () {
    function LauncherControl() {
    }
    LauncherControl.prototype.make = function () {
        var host = document.createElement('div');
        host.className = "form-group";
        var label = document.createElement('label');
        label.className = "col-sm-3 control-label";
        label.innerText = this.label();
        host.appendChild(label);
        var col = document.createElement('div');
        col.className = "col-sm-6";
        var group = document.createElement('div');
        group.className = "input-group";
        col.appendChild(group);
        host.appendChild(col);
        this.create(col, group);
        return host;
    };
    return LauncherControl;
}());
var QueueControl = (function (_super) {
    __extends(QueueControl, _super);
    function QueueControl(queues) {
        var _this = _super.call(this) || this;
        _this.queues = queues;
        return _this;
    }
    QueueControl.prototype.create = function (column, group) {
        this.select = document.createElement('select');
        this.select.className = "form-control";
        for (var _i = 0, _a = this.queues; _i < _a.length; _i++) {
            var val = _a[_i];
            var option = document.createElement('option');
            option.value = val;
            option.text = val;
            this.select.add(option);
        }
        group.appendChild(this.select);
    };
    QueueControl.prototype.value = function () {
        return this.select.options[this.select.selectedIndex].value;
    };
    QueueControl.prototype.set = function (value) {
        for (var i = 0; i < this.select.options.length; i++) {
            if (this.select.options[i].value === value) {
                this.select.selectedIndex = i;
                break;
            }
        }
    };
    QueueControl.prototype.label = function () {
        return "Queue";
    };
    return QueueControl;
}(LauncherControl));
var ImageControl = (function (_super) {
    __extends(ImageControl, _super);
    function ImageControl(images, defaultImage, allowUnknown) {
        var _this = _super.call(this) || this;
        _this.images = images;
        _this.defaultImage = defaultImage;
        _this.allowUnknown = allowUnknown;
        return _this;
    }
    ImageControl.prototype.create = function (column, group) {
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
    };
    ImageControl.prototype.buildSelect = function () {
        var _this = this;
        this.clear();
        this.select = document.createElement('select');
        this.select.className = "form-control";
        if (!this.defaultImage) {
            var def = document.createElement('option');
            def.value = "";
            def.text = "Default";
            this.select.add(def);
        }
        for (var _i = 0, _a = this.images; _i < _a.length; _i++) {
            var val = _a[_i];
            var option = document.createElement('option');
            option.value = val;
            option.text = val;
            if (val === this.defaultImage) {
                option.selected = true;
                option.text += " (default)";
            }
            this.select.add(option);
        }
        if (this.allowUnknown) {
            var other = document.createElement('option');
            other.value = "other";
            other.text = "Other...";
            this.select.add(other);
            this.select.addEventListener('change', function (evt) {
                if (_this.select.selectedIndex === _this.select.options.length - 1) {
                    _this.buildInput();
                }
            });
        }
        this.group.appendChild(this.select);
    };
    ImageControl.prototype.buildInput = function () {
        var _this = this;
        this.clear();
        this.input = document.createElement('input');
        this.input.type = "text";
        this.input.className = "form-control";
        this.group.appendChild(this.input);
        if (this.images && this.images.length > 0) {
            var more = document.createElement('a');
            more.innerText = "Show list";
            more.addEventListener('click', function (evt) {
                _this.buildSelect();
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
    };
    ImageControl.prototype.buildFixed = function () {
        var fixed = document.createElement('p');
        if (this.defaultImage) {
            this.fixed = this.defaultImage;
            fixed.innerText = this.defaultImage;
        }
        else {
            this.fixed = "";
            fixed.innerText = "Default";
        }
        this.group.appendChild(fixed);
    };
    ImageControl.prototype.value = function () {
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
    };
    ImageControl.prototype.set = function (value) {
        if (this.select !== null) {
            for (var i = 0; i < this.select.options.length; i++) {
                if (this.select.options[i].value === value) {
                    this.select.selectedIndex = i;
                    break;
                }
            }
        }
        else if (this.input !== null) {
            this.input.value = value;
        }
    };
    ImageControl.prototype.label = function () {
        return "Image";
    };
    ImageControl.prototype.clear = function () {
        this.group.innerHTML = "";
        this.select = null;
        this.input = null;
    };
    return ImageControl;
}(LauncherControl));
var PlacementControl = (function (_super) {
    __extends(PlacementControl, _super);
    function PlacementControl(name, values) {
        var _this = _super.call(this) || this;
        _this.name = name;
        _this.values = values;
        _this.select = null;
        _this.input = null;
        return _this;
    }
    PlacementControl.prototype.label = function () {
        return this.name.substr(0, 1).toUpperCase() + this.name.substr(1);
    };
    PlacementControl.prototype.create = function (column, group) {
        if (this.values.length > 0) {
            var select = document.createElement('select');
            select.className = "form-control";
            var defaultVal = document.createElement('option');
            defaultVal.value = "";
            defaultVal.text = "Default";
            select.add(defaultVal);
            for (var _i = 0, _a = this.values; _i < _a.length; _i++) {
                var val = _a[_i];
                var option = document.createElement('option');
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
            this.input.className = "form-control";
            group.appendChild(this.input);
        }
    };
    PlacementControl.prototype.constraint = function () {
        var val = "";
        if (this.input !== null)
            val = this.input.value.trim();
        else if (this.select !== null)
            val = this.select.options[this.select.selectedIndex].value;
        if (val === "")
            return null;
        return {
            name: name,
            value: val
        };
    };
    PlacementControl.prototype.set = function (value) {
        if (this.input !== null) {
            this.input.value = value;
        }
        else if (this.select !== null) {
            for (var i = 0; i < this.select.options.length; i++) {
                if (this.select.options[i].value === value) {
                    this.select.selectedIndex = i;
                    break;
                }
            }
        }
    };
    return PlacementControl;
}(LauncherControl));
var ResourceControl = (function (_super) {
    __extends(ResourceControl, _super);
    function ResourceControl(limit) {
        var _this = _super.call(this) || this;
        _this.limit = limit;
        return _this;
    }
    ResourceControl.prototype.resourceUnits = function (limitType) {
        var units = "";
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
    };
    ResourceControl.prototype.label = function () {
        var description = "";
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
    };
    ResourceControl.prototype.create = function (column, group) {
        var units = this.resourceUnits(this.limit.type);
        var input = document.createElement('input');
        input.type = "text";
        input.className = "form-control";
        group.appendChild(input);
        if (units !== "") {
            var unitLabel = document.createElement('div');
            unitLabel.innerText = units;
            unitLabel.className = "input-group-addon";
            group.appendChild(unitLabel);
        }
        var hint = document.createElement('small');
        column.appendChild(hint);
        this.input = new LimitInput(input, hint, this.limit, units);
    };
    ResourceControl.prototype.value = function () {
        if (this.input.value() === "") {
            return null;
        }
        return {
            type: this.limit.type,
            value: this.input.value()
        };
    };
    ResourceControl.prototype.set = function (value) {
        this.input.set(value);
    };
    return ResourceControl;
}(LauncherControl));
var LauncherUI = (function () {
    function LauncherUI(host, input) {
        this.host = host;
        this.input = input;
    }
    LauncherUI.prototype.initialize = function () {
        var _this = this;
        this.host.innerText = "Loading...";
        var xhr = new XMLHttpRequest();
        xhr.open('get', 'job_launcher_rpc/get_info');
        xhr.onload = function (evt) {
            var result = null;
            try {
                result = JSON.parse(xhr.responseText);
            }
            catch (e) {
                _this.host.innerText = "Failed to parse result: " + xhr.responseText;
                return;
            }
            if (result.hasOwnProperty("error")) {
                console.log("Failed to execute job_launcher_rpc/get_info");
                console.log(result);
                _this.renderError(result.error);
                return;
            }
            try {
                _this.renderUI(result);
            }
            catch (e) {
                _this.host.innerText = "Failed to render UI from server result: " + xhr.responseText;
            }
        };
        xhr.onerror = function (evt) {
            _this.host.innerText = xhr.statusText;
        };
        xhr.send();
    };
    LauncherUI.prototype.renderError = function (error) {
        this.host.innerHTML = "";
        var bar = document.createElement('div');
        bar.className = "alert alert-danger";
        bar.innerText = "Error " + error.code + ": " + error.message;
        this.host.appendChild(bar);
        var msg = document.createElement('p');
        msg.innerText = error.error.category + " error " + error.error.code + ": " +
            error.error.message;
        this.host.appendChild(msg);
    };
    LauncherUI.prototype.renderUI = function (info) {
        var _this = this;
        if (!this.input.show_non_interactive_clusters) {
            info.clusters = info.clusters.filter(function (item, index) { return item.supports_interactive_sessions; });
        }
        this.info = info;
        this.host.innerHTML = "";
        var form = document.createElement('form');
        form.className = "form-horizontal";
        var nameGroup = document.createElement('div');
        nameGroup.className = "form-group";
        var nameLabel = document.createElement('label');
        nameLabel.innerText = "Session Name";
        nameLabel.className = "col-sm-3 control-label";
        nameGroup.appendChild(nameLabel);
        var nameHost = document.createElement('div');
        nameHost.className = "col-sm-6 input-group";
        var nameInput = document.createElement('input');
        nameInput.type = "text";
        nameInput.value = this.input.default_name;
        nameInput.placeholder = "New Session";
        nameInput.maxLength = 30;
        nameInput.className = "form-control";
        nameHost.appendChild(nameInput);
        nameGroup.appendChild(nameHost);
        this.name = nameInput;
        form.appendChild(nameGroup);
        var clusterGroup = document.createElement('div');
        clusterGroup.className = "form-group";
        var clusterLabel = document.createElement('label');
        clusterLabel.innerText = "Cluster";
        clusterLabel.className = "col-sm-3 control-label";
        clusterGroup.appendChild(clusterLabel);
        var clusterHost = document.createElement('div');
        clusterHost.className = "col-sm-6 input-group";
        this.cluster = document.createElement('select');
        this.cluster.className = "form-control";
        for (var _i = 0, _a = info.clusters; _i < _a.length; _i++) {
            var cluster = _a[_i];
            var option = document.createElement('option');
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
        this.cluster.addEventListener("change", function (evt) {
            _this.showClusterOptions(_this.cluster.selectedIndex);
        });
        clusterHost.appendChild(this.cluster);
        clusterGroup.appendChild(clusterHost);
        form.appendChild(clusterGroup);
        this.options = document.createElement('fieldset');
        form.appendChild(this.options);
        this.host.appendChild(form);
        this.showClusterOptions(this.cluster.selectedIndex);
    };
    LauncherUI.prototype.hasCollection = function (collection) {
        return typeof collection !== "undefined" &&
            collection !== null &&
            collection.length > 0;
    };
    LauncherUI.prototype.showClusterOptions = function (index) {
        this.options.innerHTML = "";
        this.image = null;
        this.limits = new Array();
        this.constraints = new Array();
        if (this.info.clusters.length == 0)
            return;
        var cluster = this.info.clusters[index];
        if (!this.hasCollection(cluster.resourceLimits) &&
            !this.hasCollection(cluster.placementConstraints) &&
            !this.hasCollection(cluster.queues) &&
            !this.hasCollection(cluster.images)) {
            return;
        }
        var legend = document.createElement('legend');
        legend.innerText = 'Options';
        legend.className = 'options';
        this.options.appendChild(legend);
        if (this.hasCollection(cluster.resourceLimits)) {
            for (var _i = 0, _a = cluster.resourceLimits; _i < _a.length; _i++) {
                var limit = _a[_i];
                var control = new ResourceControl(limit);
                this.limits.push(control);
                this.options.appendChild(control.make());
                if (this.resuming()) {
                    for (var _b = 0, _c = this.input.launch_spec.resource_limits; _b < _c.length; _b++) {
                        var l = _c[_b];
                        if (l.type === limit.type) {
                            control.set(l.value);
                            break;
                        }
                    }
                }
            }
        }
        if (this.hasCollection(cluster.placementConstraints)) {
            var constraints = {};
            for (var _d = 0, _e = cluster.placementConstraints; _d < _e.length; _d++) {
                var constraint = _e[_d];
                if (typeof constraints[constraint.name] === "undefined") {
                    constraints[constraint.name] = new Array();
                }
                if (typeof constraint.value === "string") {
                    constraints[constraint.name].push(constraint.value);
                }
            }
            for (var constraint in constraints) {
                var control = new PlacementControl(constraint, constraints[constraint]);
                this.constraints.push(control);
                this.options.appendChild(control.make());
                if (this.resuming()) {
                    for (var _f = 0, _g = this.input.launch_spec.placement_constraints; _f < _g.length; _f++) {
                        var p = _g[_f];
                        if (p.name === constraint) {
                            control.set(p.value);
                            break;
                        }
                    }
                }
            }
        }
        if (this.hasCollection(cluster.queues)) {
            var control = new QueueControl(cluster.queues);
            this.queue = control;
            this.options.appendChild(control.make());
            if (this.resuming() && this.hasCollection(this.input.launch_spec.queues)) {
                control.set(this.input.launch_spec.queues[0]);
            }
        }
        if (cluster.supportsContainers &&
            (this.hasCollection(cluster.images) || cluster.allowUnknownImages || cluster.defaultImage || this.info.default_image)) {
            var defaultImage = "";
            if (this.info.default_image) {
                defaultImage = this.info.default_image;
            }
            else if (cluster.defaultImage) {
                defaultImage = cluster.defaultImage;
            }
            var control = new ImageControl(cluster.images, defaultImage, cluster.allowUnknownImages);
            this.image = control;
            this.options.appendChild(control.make());
            if (this.resuming()) {
                control.set(this.input.launch_spec.container_image);
            }
        }
    };
    LauncherUI.prototype.getLaunchSpec = function () {
        var spec = {};
        spec.name = this.name.value;
        var selected = this.cluster.options[this.cluster.selectedIndex];
        spec.cluster = selected.value;
        var ok = true;
        for (var _i = 0, _a = this.limits; _i < _a.length; _i++) {
            var limit = _a[_i];
            if (!limit.input.validateInput())
                ok = false;
        }
        if (!ok) {
            return null;
        }
        spec.placement_constraints = new Array();
        for (var _b = 0, _c = this.constraints; _b < _c.length; _b++) {
            var constraint = _c[_b];
            var placement = constraint.constraint();
            if (placement !== null) {
                spec.placement_constraints.push(placement);
            }
        }
        spec.resource_limits = new Array();
        for (var _d = 0, _e = this.limits; _d < _e.length; _d++) {
            var limit = _e[_d];
            var value = limit.value();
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
    };
    LauncherUI.prototype.resuming = function () {
        return typeof (this.input.launch_spec) !== "undefined" &&
            this.input.launch_spec !== null;
    };
    return LauncherUI;
}());
function launcherUi(host, input) {
    var ui = new LauncherUI(host, input);
    ui.initialize();
    return ui;
}
if (!Array.prototype.find) {
    Object.defineProperty(Array.prototype, 'find', {
        value: function (predicate) {
            if (this == null) {
                throw new TypeError('"this" is null or not defined');
            }
            var o = Object(this);
            var len = o.length >>> 0;
            if (typeof predicate !== 'function') {
                throw new TypeError('predicate must be a function');
            }
            var thisArg = arguments[1];
            var k = 0;
            while (k < len) {
                var kValue = o[k];
                if (predicate.call(thisArg, kValue, k, o)) {
                    return kValue;
                }
                k++;
            }
            return undefined;
        }
    });
}
if (!Array.prototype.filter) {
    Array.prototype.filter = function (func, thisArg) {
        'use strict';
        if (!(typeof func === 'function') && this)
            throw new TypeError();
        var len = this.length >>> 0, res = new Array(len), t = this, c = 0, i = -1;
        if (thisArg === undefined) {
            while (++i !== len) {
                if (i in this) {
                    if (func(t[i], i, t)) {
                        res[c++] = t[i];
                    }
                }
            }
        }
        else {
            while (++i !== len) {
                if (i in this) {
                    if (func.call(thisArg, t[i], i, t)) {
                        res[c++] = t[i];
                    }
                }
            }
        }
        res.length = c;
        return res;
    };
}
var Formatter = (function () {
    function Formatter() {
        var canvas = document.createElement("canvas");
        this.ctx = canvas.getContext("2d");
    }
    Formatter.prototype.formatPath = function (path, font, width) {
        if (path === "~")
            return "(Home)";
        this.ctx.font = font;
        var measuredWidth = this.ctx.measureText(path).width;
        var parts = path.split("/");
        var ellipsis = 0;
        while (measuredWidth > width) {
            if (parts.length > 4) {
                ellipsis = 2;
            }
            else if (parts.length > 2) {
                ellipsis = 1;
            }
            else if (parts.length === 2) {
                ellipsis = 0;
            }
            else {
                break;
            }
            parts.splice(ellipsis, 1, "\u2026");
            path = parts.join("/");
            parts.splice(ellipsis, 1);
            measuredWidth = this.ctx.measureText(path).width;
        }
        if (measuredWidth > width && parts.length === 1) {
            path = parts[0];
        }
        return path;
    };
    Formatter.prototype.formatTime = function (ms, inSeconds) {
        var now = new Date();
        var then = new Date(inSeconds ? ms * 1000 : ms);
        if (then.toLocaleDateString() === now.toLocaleDateString())
            return then.toLocaleTimeString();
        else
            return then.toLocaleDateString();
    };
    Formatter.prototype.formatToday = function (ms) {
        var now = new Date();
        var then = new Date(ms);
        if (then.toLocaleDateString() === now.toLocaleDateString())
            return true;
        else
            return false;
    };
    Formatter.prototype.formatSize = function (bytes) {
        var labels = ["B", "KB", "MB", "GB", "TB", "PB"];
        var i = 0, divisor = 1;
        for (; (bytes / divisor) > 1024 && i < labels.length; i++)
            divisor *= 1024;
        return Math.round(bytes / divisor) + " " + labels[i];
    };
    Formatter.prototype.formatISODate = function (date) {
        var d = new Date(date);
        return d.toLocaleDateString() + " " + d.toLocaleTimeString();
    };
    Formatter.prototype.apply = function (model, key, inputKey, outputKey, fun, args) {
        for (var i = 0; i < model[key].length; i++) {
            if (model[key][i][inputKey]) {
                model[key][i][outputKey] = fun.apply(this, [model[key][i][inputKey]].concat(args));
            }
        }
    };
    return Formatter;
}());
var DisplayModel = (function () {
    function DisplayModel(model) {
        var _this = this;
        for (var i = 0; i < model.shared_projects.length; i++) {
            var project = model.shared_projects[i];
            var inMru = false;
            for (var j = 0; j < model.projects.length; j++) {
                if (model.projects[j].id === project.project_id) {
                    model.projects[j].is_shared = true;
                    inMru = true;
                    break;
                }
            }
            if (inMru)
                continue;
            var projectName = project.project_dir.substring(project.project_dir.lastIndexOf("/") + 1);
            var lastUsed = project.shared_at;
            if (project.share_times) {
                for (var j = 0; j < project.share_times.length; j++) {
                    if (project.share_times[j].user === model.username) {
                        lastUsed = project.share_times[j].time;
                        break;
                    }
                }
            }
            model.projects.push({
                id: project.project_id,
                last_used: lastUsed,
                name: projectName,
                owner: project.project_owner,
                path: project.project_dir,
                url: project.url,
                is_shared: true,
                canonical_path: project.canonical_path
            });
        }
        model.projects.sort(function (p1, p2) {
            return p2.last_used - p1.last_used;
        });
        if (model.projects.length > 15) {
            model.projects = model.projects.slice(0, 15);
        }
        DisplayModel.formatter.apply(model, "projects", "last_used", "last_used_formatted", DisplayModel.formatter.formatTime, [false]);
        DisplayModel.formatter.apply(model, "projects", "last_used", "last_used_today", DisplayModel.formatter.formatToday, []);
        DisplayModel.formatter.apply(model, "recently_published", "when", "when_formatted", DisplayModel.formatter.formatTime, [true]);
        DisplayModel.formatter.apply(model, "sessions", "last_used", "last_used_formatted", DisplayModel.formatter.formatTime, [false]);
        DisplayModel.formatter.apply(model, "sessions", "suspend_size", "suspend_size_formatted", DisplayModel.formatter.formatSize, []);
        var widthThresholds = [
            [1200, 275, 200],
            [992, 225, 155,],
            [768, 275, 110]
        ];
        var pathFont = "12px 'Lucida Sans', 'DejaVu Sans', 'Lucida Grande', " +
            "'Segoe UI', Verdana, Helvetica, sans-serif";
        for (var i = 0; i < widthThresholds.length; i++) {
            if (window.innerWidth >= widthThresholds[i][0] ||
                i === (widthThresholds.length - 1)) {
                DisplayModel.formatter.apply(model, "sessions", "working_dir", "working_dir_formatted", DisplayModel.formatter.formatPath, [pathFont, widthThresholds[i][1]]);
                DisplayModel.formatter.apply(model, "sessions", "display_name", "display_name_formatted", DisplayModel.formatter.formatPath, ["bold " + pathFont, widthThresholds[i][1]]);
                DisplayModel.formatter.apply(model, "projects", "path", "path_formatted", DisplayModel.formatter.formatPath, [pathFont, widthThresholds[i][2]]);
                DisplayModel.formatter.apply(model, "recently_published", "appPath", "path_formatted", DisplayModel.formatter.formatPath, [pathFont, widthThresholds[i][2]]);
                break;
            }
        }
        model.published_apps = [];
        model.published_reports = [];
        for (var i = 0; i < model.recently_published.length; i++) {
            var published = model.recently_published[i];
            var ext = published.appPath.substring(published.appPath.lastIndexOf(".") + 1);
            if (ext === "R" || ext === "r" || ext.length > 4) {
                model.published_apps.push(published);
            }
            else {
                model.published_reports.push(published);
            }
        }
        for (var _i = 0, _a = model.sessions; _i < _a.length; _i++) {
            var session = _a[_i];
            session.job_status = null;
            session.pending = false;
        }
        if (model.jobs) {
            model.jobs = model.jobs.filter(function (job) {
                return !_this.bindSessionJob(model, job);
            });
        }
        this.sortJobs(model);
        for (var _b = 0, _c = model.sessions; _b < _c.length; _b++) {
            var session = _c[_b];
            session.idle = session.running && !session.executing;
            if (!session.running && !session.pending && model.launcher_sessions) {
                session.launch_url = "javascript:resumeSession('" + session.id + "')";
                session.quit_url = "javascript:quitSession('" + session.id + "')";
            }
            else {
                session.launch_url = session.url;
                session.quit_url = session.url + "?action=quit_to_home";
            }
        }
        model.has_sessions = model.sessions.length > 0;
        model.has_projects = model.projects.length > 0;
        model.has_apps = model.published_apps.length > 0;
        model.has_reports = model.published_reports.length > 0;
        model.has_published = model.has_apps || model.has_reports;
        model.short_commit = model.commit.substr(0, 8);
        model.sessions.sort(function (a, b) {
            return a.created - b.created;
        });
        this.model = model;
    }
    DisplayModel.prototype.project = function (projectId) {
        for (var _i = 0, _a = this.model.projects; _i < _a.length; _i++) {
            var project = _a[_i];
            if (project.id === projectId)
                return project;
        }
        return null;
    };
    DisplayModel.prototype.session = function (sessionId) {
        for (var _i = 0, _a = this.model.sessions; _i < _a.length; _i++) {
            var session = _a[_i];
            if (session.id === sessionId)
                return session;
        }
        return null;
    };
    DisplayModel.prototype.bindSessionJob = function (model, job) {
        job.lastUpdateTime = DisplayModel.formatter.formatISODate(job.lastUpdateTime);
        for (var _i = 0, _a = model.sessions; _i < _a.length; _i++) {
            var session = _a[_i];
            var isSession = false;
            var name_1 = "";
            for (var _b = 0, _c = job.tags; _b < _c.length; _b++) {
                var tag = _c[_b];
                if (tag === session.id) {
                    isSession = true;
                }
                else if (tag.substr(0, DisplayModel.SessionNameTag.length) ===
                    DisplayModel.SessionNameTag) {
                    name_1 = tag.substr(DisplayModel.SessionNameTag.length + 1);
                }
            }
            if (isSession) {
                if (typeof (session.job_start_time) === "string") {
                    var jobDate = new Date(job.submissionTime);
                    var sessionDate = new Date(session.job_start_time);
                    if (sessionDate > jobDate) {
                        return true;
                    }
                }
                session.job_status = job.status;
                session.pending = job.status === "Pending";
                session.job_id = job.id;
                session.job_start_time = job.submissionTime;
                if (name_1.length > 0) {
                    session.display_name = name_1;
                    session.display_name_formatted = name_1;
                }
                return true;
            }
        }
        return false;
    };
    DisplayModel.prototype.updateJobStatus = function (update) {
        var dirty = false;
        for (var _i = 0, _a = this.model.sessions; _i < _a.length; _i++) {
            var session = _a[_i];
            if (session.job_id === update.jobId) {
                if (session.job_status !== update.status) {
                    session.job_status = update.status;
                    session.pending = update.status === "Pending";
                    if (update.status === "Running") {
                        session.running = true;
                        session.idle = true;
                    }
                    dirty = true;
                }
                break;
            }
        }
        for (var _b = 0, _c = this.model.jobs; _b < _c.length; _b++) {
            var job = _c[_b];
            if (job.id === update.jobId) {
                if (job.status !== update.status) {
                    job.status = update.status;
                    dirty = true;
                }
                break;
            }
        }
        if (dirty) {
            this.sortJobs(this.model);
        }
        return dirty;
    };
    DisplayModel.prototype.sortJobs = function (model) {
        model.active_jobs = [];
        model.completed_jobs = [];
        for (var _i = 0, _a = model.jobs; _i < _a.length; _i++) {
            var job = _a[_i];
            var session = job.tags.find(function (s) { return s === "rstudio-r-session"; });
            if (typeof (session) !== "undefined")
                continue;
            switch (job.status) {
                case "Pending":
                case "Running":
                case "Suspended":
                    model.active_jobs.push(job);
                    break;
                case "Canceled":
                case "Failed":
                case "Finished":
                case "Killed":
                    model.completed_jobs.push(job);
                    break;
            }
        }
        model.has_active_jobs = model.active_jobs.length > 0;
        model.has_completed_jobs = model.completed_jobs.length > 0;
    };
    DisplayModel.prototype.newSessionName = function (projectId) {
        var _this = this;
        var base = "R Session";
        var project = this.project(projectId);
        if (project !== null) {
            base = project.name;
        }
        var isUnique = function (name) {
            for (var _i = 0, _a = _this.model.sessions; _i < _a.length; _i++) {
                var session = _a[_i];
                if (name === session.display_name ||
                    name === session.display_name_formatted ||
                    name === session.label) {
                    return false;
                }
            }
            return true;
        };
        if (isUnique(base))
            return base;
        for (var suffix = 2; suffix < 1000; suffix++) {
            var candidate = base + " " + suffix;
            if (isUnique(candidate))
                return candidate;
        }
        return base;
    };
    DisplayModel.formatter = new Formatter();
    DisplayModel.SessionNameTag = "rstudio-r-session-name";
    return DisplayModel;
}());
var SessionLauncher = (function () {
    function SessionLauncher(params, username, projectId, workingDir) {
        this.params = params;
        this.username = username;
        this.projectId = projectId;
        this.workingDir = workingDir;
    }
    SessionLauncher.prototype.getErrorMessage = function (error) {
        var description = error.properties["description"];
        var message = error.error.message || error.message || "";
        if (typeof description === "undefined")
            return message;
        else
            return message + ": " + description;
    };
    SessionLauncher.prototype.deleteSessionDir = function (sessionId) {
        $.ajax("delete_session_dir", {
            method: "POST",
            data: JSON.stringify({
                session_id: sessionId
            })
        });
    };
    SessionLauncher.prototype.launch = function (onSuccess) {
        var that = this;
        var request = $.ajax("new_session_url", {
            method: "POST",
            dataType: "json",
            contentType: "application/json",
            data: JSON.stringify({
                project_id: that.projectId,
                working_directory: that.workingDir,
                launch_parameters: that.params
            }),
            success: function (newSession) {
                newSession.when = Date.now();
                that.launchSession(newSession, onSuccess);
            },
            error: function (jqXHR, exception) {
                if (jqXHR.statusText !== "abort") {
                    alert("Could not allocate a new session.\n" +
                        jqXHR.statusText + ": " + exception);
                }
            }
        });
    };
    SessionLauncher.prototype.relaunch = function (session, onSuccess) {
        this.launchSession({
            url: session.url,
            id: session.id,
            when: Date.now()
        }, onSuccess);
    };
    SessionLauncher.prototype.launchSession = function (newSession, onSuccess) {
        var that = this;
        $.ajax("job_launcher_rpc/launch_session", {
            method: "POST",
            data: JSON.stringify({
                session_url: newSession.url,
                username: that.username,
                launch_parameters: that.params
            }),
            contentType: "application/json; charset=utf-8",
            dataType: "json",
            success: function (result) {
                if (typeof result.error === "undefined") {
                    onSuccess(newSession);
                    return;
                }
                that.deleteSessionDir(newSession.id);
                var error = result.error;
                var errorMessage = that.getErrorMessage(error);
                alert("Could not launch session.\n" + errorMessage);
            },
            error: function (jqXHR, exception) {
                console.log("Could not launch new session.\n" +
                    jqXHR.statusText + ": " + exception);
            }
        });
    };
    return SessionLauncher;
}());
var ModelUpdate;
(function (ModelUpdate) {
    ModelUpdate[ModelUpdate["UpdateInitial"] = 0] = "UpdateInitial";
    ModelUpdate[ModelUpdate["UpdateResume"] = 1] = "UpdateResume";
})(ModelUpdate || (ModelUpdate = {}));
function allSessionBoxes() {
    return document.querySelectorAll('input[name=sessionCheckboxes]');
}
function selectedSessionBoxes() {
    return document.querySelectorAll('input[name=sessionCheckboxes]:checked');
}
function sessionBox(session) {
    return document.querySelector("input[type='checkbox'][value='" + session + "']");
}
function initBehavior() {
    function setSessionHighlight(id, highlight) {
        var matching = $("div[data-project-id='" + id + "']");
        if (highlight)
            matching.addClass("hijack");
        else
            matching.removeClass("hijack");
    }
    $(".project-link").mouseover(function (evt) {
        var link = evt.target;
        setSessionHighlight(link.getAttribute("data-project-id"), true);
    });
    $(".project-link").mouseout(function (evt) {
        var link = evt.target;
        setSessionHighlight(link.getAttribute("data-project-id"), false);
    });
    for (var _i = 0, _a = ["#no-sessions-modal", "#launcher-modal", "#session-tools-modal"]; _i < _a.length; _i++) {
        var modal = _a[_i];
        $(modal).on("hidden.bs.modal", function () {
            if (displayStale) {
                syncViewToModel(display);
            }
        });
    }
}
var modelXHR = null;
var statusXHR = null;
function cancelActiveUpdate() {
    if (modelXHR !== null) {
        modelXHR.abort();
        modelXHR = null;
    }
}
var hidden, visibilityChange;
if (typeof document.hidden !== "undefined") {
    hidden = "hidden";
    visibilityChange = "visibilitychange";
}
else if (typeof document.mozHidden !== "undefined") {
    hidden = "mozHidden";
    visibilityChange = "mozvisibilitychange";
}
else if (typeof document.msHidden !== "undefined") {
    hidden = "msHidden";
    visibilityChange = "msvisibilitychange";
}
else if (typeof document.webkitHidden !== "undefined") {
    hidden = "webkitHidden";
    visibilityChange = "webkitvisibilitychange";
}
function pageIsHidden() {
    if (typeof document[hidden] !== "undefined")
        return document[hidden];
    else
        return false;
}
var display = null;
var displayStale = false;
function syncViewToModel(model) {
    var backdrop = document.getElementsByClassName("modal-backdrop");
    if (backdrop.length > 0) {
        displayStale = true;
        return;
    }
    displayStale = false;
    if (pendingSession !== null) {
        for (var _i = 0, _a = display.model.sessions; _i < _a.length; _i++) {
            var session = _a[_i];
            if (session.id === pendingSession.id &&
                session.job_status === "Running" &&
                (Date.now() - pendingSession.when) < 2000) {
                window.location.href = pendingSession.url;
                return;
            }
        }
    }
    pendingSession = null;
    var checkedBoxes = selectedSessionBoxes();
    var completedClass = null;
    var completedRow = document.getElementById("completed-row");
    if (completedRow !== null) {
        completedClass = completedRow.className;
    }
    var template = $('#viewTemplate').html();
    var html = Mustache.to_html(template, display.model);
    $('#view').html(html);
    for (var i = 0; i < checkedBoxes.length; ++i) {
        var checkBox = sessionBox(checkedBoxes[i].value);
        if (checkBox) {
            checkBox.checked = true;
        }
    }
    if (completedClass !== null) {
        document.getElementById("completed-row").className = completedClass;
    }
    syncSelectAll();
    Object.keys(opacityChangedSessions).forEach(function (session) {
        var checkBox = sessionBox(session);
        if (checkBox) {
            var parent_1 = checkBox.parentElement;
            parent_1.style.opacity = "0.5";
        }
    });
    for (var _b = 0, _c = Object.keys(opacityChangedSessions); _b < _c.length; _b++) {
        var session = _c[_b];
        var modelSession = display.session(session);
        if (modelSession === null)
            continue;
        if (!modelSession.running) {
            var checkBox = sessionBox(session);
            if (checkBox) {
                checkBox.checked = false;
                var parent_2 = checkBox.parentElement;
                parent_2.style.opacity = "1.0";
            }
            delete opacityChangedSessions[session];
        }
    }
    ;
    initBehavior();
}
function updateModel(type) {
    cancelActiveUpdate();
    var timestamp = 0;
    if (type == ModelUpdate.UpdateResume) {
        if (display && display.model) {
            timestamp = display.model.timestamp;
        }
    }
    if (statusXHR === null || statusXHR.readyState !== XMLHttpRequest.LOADING) {
        var statusBytes_1 = 0;
        statusXHR = new XMLHttpRequest();
        statusXHR.open('POST', 'job_launcher_rpc/status_stream');
        statusXHR.setRequestHeader("Content-Type", "application/json");
        statusXHR.onprogress = function (progress) {
            var result = statusXHR.responseText.substr(statusBytes_1);
            statusBytes_1 = statusXHR.responseText.length;
            if (display === null)
                return;
            var dirty = false;
            var lines = result.split(/\r?\n/);
            for (var _i = 0, lines_1 = lines; _i < lines_1.length; _i++) {
                var line = lines_1[_i];
                if (line.length < 1)
                    continue;
                var update = null;
                try {
                    update = JSON.parse(line);
                }
                catch (e) {
                    console.log("Can't parse job status JSON '" + line + "'");
                }
                if (update !== null) {
                    dirty = dirty || display.updateJobStatus(update);
                }
            }
            if (dirty) {
                syncViewToModel(display);
            }
        };
        statusXHR.send(JSON.stringify([
            "",
            "*",
        ]));
    }
    modelXHR = $.ajax("model?timestamp=" + timestamp, {
        success: function (model) {
            display = new DisplayModel(model);
            syncViewToModel(display);
            if (!pageIsHidden())
                updateModel(ModelUpdate.UpdateResume);
        },
        error: function (jqXHR, exception) {
            if (jqXHR.statusText !== "abort") {
                console.log("Error updating model: ");
                console.log(jqXHR);
                console.log(exception);
            }
        }
    });
}
function handlePageVisibilty() {
    if (typeof document.addEventListener !== "undefined" &&
        typeof document[hidden] !== "undefined") {
        document.addEventListener(visibilityChange, function () {
            if (pageIsHidden()) {
                cancelActiveUpdate();
            }
            else {
                updateModel(ModelUpdate.UpdateResume);
            }
        }, false);
    }
}
function getSessionObject(sessionId) {
    if (display.model) {
        return display.model.sessions.find(function (element) { return element.id === sessionId; });
    }
}
function getSelectedSessions(operation) {
    var sessionIds = "";
    var filtered = false;
    var checkedBoxes = selectedSessionBoxes();
    for (var i = 0; i < checkedBoxes.length; ++i) {
        var sessionId = checkedBoxes[i].value;
        if (operation === "suspend") {
            var session = getSessionObject(sessionId);
            if (session && !session.running) {
                filtered = true;
                checkedBoxes[i].checked = false;
                continue;
            }
        }
        sessionIds += (sessionId + ",");
    }
    sessionIds = sessionIds.replace(/,+$/, "");
    return [sessionIds, filtered];
}
var pendingSession = null;
var opacityChangedSessions = {};
function launchEmptySession() {
    launchProjectSession(display.model.empty_project_id, "~");
}
function resumeSession(sessionId) {
    var session = display.session(sessionId);
    if (session === null) {
        alert("No session '" + sessionId + "' found.");
        return;
    }
    $('#launcher-modal-title').text("Resume Session");
    $('#launcher-modal-ok').text("Resume Session");
    var modal = $("#launcher-modal");
    var launcher = launcherUi(document.getElementById("launcher-modal-body"), {
        default_name: session.display_name,
        launch_spec: session.launch_parameters,
        show_non_interactive_clusters: false
    });
    modal.modal('show');
    launchWhenConfirmed(launcher, session.id, session.project_id, session.working_dir);
}
function launchWhenConfirmed(launcher, sessionId, projectId, workingDir) {
    $('#launcher-modal-ok').off();
    $('#launcher-modal-ok').on('click', function (evt) {
        var params = launcher.getLaunchSpec();
        if (params === null) {
            return;
        }
        var sessionLauncher = new SessionLauncher(params, display.model.username, projectId, workingDir);
        var modal = $("#launcher-modal");
        modal.modal('hide');
        var launchComplete = function (newSession) {
            pendingSession = newSession;
            updateModel(ModelUpdate.UpdateInitial);
        };
        if (sessionId === null) {
            sessionLauncher.launch(launchComplete);
        }
        else {
            sessionLauncher.relaunch(display.session(sessionId), launchComplete);
        }
    });
}
function launchProjectSession(projectId, workingDir) {
    if (!display.model.launcher_sessions) {
        var request = $.ajax("new_session_url", {
            method: "POST",
            dataType: "json",
            contentType: "application/json",
            data: JSON.stringify({
                project_id: projectId,
                working_directory: workingDir
            }),
            success: function (session) {
                window.location.href = session.url;
            },
            error: function (jqXHR, exception) {
                alert("Could not get new session URL.\n" +
                    jqXHR.statusText + ": " + exception);
            }
        });
        return;
    }
    var title = "New R Session";
    var ok = "Start Session";
    var project = display.project(projectId);
    if (project !== null) {
        title = "New Project Session: " + project.name;
        ok = "Start Project";
    }
    $('#launcher-modal-title').text(title);
    $('#launcher-modal-ok').text(ok);
    var modal = $("#launcher-modal");
    var launcher = launcherUi(document.getElementById("launcher-modal-body"), {
        default_name: display.newSessionName(projectId),
        launch_spec: null,
        show_non_interactive_clusters: false
    });
    modal.modal('show');
    launchWhenConfirmed(launcher, null, projectId, workingDir);
}
function performSessionOperation(operation) {
    var ret = getSelectedSessions(operation);
    var selectedSessions = ret[0];
    var filtered = ret[1];
    var operationString = "";
    var operationTitle = "";
    if (operation === "shutdown") {
        operationString = "quit";
        operationTitle = "Quit Sessions";
    }
    else if (operation === "kill") {
        operationString = "force quit";
        operationTitle = "Force Quit Sessions";
    }
    else if (operation === "suspend") {
        operationString = "suspend";
        operationTitle = "Suspend Sessions";
    }
    if (!selectedSessions) {
        if (!filtered) {
            var notificationString = "Please select at least one session to " + operationString + ".";
            document.getElementById('no-sessions-modal-text').innerText = notificationString;
            $('#no-sessions-modal').modal("show");
        }
        return;
    }
    var confirmationString = "Are you sure you want to " + operationString + " all of the selected R sessions? ";
    if (operation !== "suspend") {
        confirmationString += "All of the open files in the sessions will be closed without saving, " +
            "and the data in the R global environment will be lost.";
    }
    if (operation === "kill") {
        confirmationString += "\n\nAdditionally, all child processes of the sessions will be killed.";
    }
    document.getElementById('session-tools-modal-text').innerText = confirmationString;
    document.getElementById('session-tools-modal-ok').innerText = operationTitle;
    $('#session-tools-modal').modal("show");
    $('#session-tools-modal-ok').one('click', function () {
        $('#session-tools-modal').modal("hide");
        var checkedBoxes = selectedSessionBoxes();
        for (var i = 0; i < checkedBoxes.length; ++i) {
            var parentElement = checkedBoxes[i].parentElement;
            parentElement.style.opacity = "0.5";
            opacityChangedSessions[checkedBoxes[i].value] = true;
        }
        window.setTimeout(function () {
            for (var i = 0; i < checkedBoxes.length; ++i) {
                var checkBox = sessionBox(checkedBoxes[i].value);
                if (checkBox) {
                    for (var j = 0; j < checkBox.parentElement.children.length; ++j) {
                        checkBox.parentElement.style.opacity = "1.0";
                    }
                }
                delete opacityChangedSessions[checkedBoxes[i].value];
            }
        }, 30000);
        var request = $.ajax(operation + "_sessions?sessionIds=" + selectedSessions, {
            success: function () {
            },
            error: function (request, exception) {
                if (request.statusText !== "abort") {
                    var operationError = "";
                    if (operation === "shutdown") {
                        operationError = "Error shutting down sessions";
                    }
                    else if (operation === "kill") {
                        operationError = "Error force quitting sessions";
                    }
                    else if (operation === "suspend") {
                        operationError = "Error suspending sessions";
                    }
                    console.log(operationError);
                    console.log(request);
                    console.log(exception);
                    alert(operationError);
                }
            }
        });
    });
    $('#session-tools-modal-cancel').one('click', function () {
        $('#session-tools-modal-ok').off();
    });
}
function applySelectAll() {
    var selected = $("#select-all").prop('checked');
    var sessions = allSessionBoxes();
    for (var i = 0; i < sessions.length; ++i) {
        sessions[i].checked = selected;
    }
    return true;
}
;
function toggleSelectAll() {
    var ele = $("#select-all");
    ele.prop('checked', !ele.prop('checked'));
    applySelectAll();
    return true;
}
function syncSelectAll() {
    var all = true;
    var sessions = allSessionBoxes();
    for (var i = 0; i < sessions.length; ++i) {
        if (!sessions[i].checked) {
            all = false;
            break;
        }
    }
    $("#select-all").prop('checked', all);
    return true;
}
$(document).ready(function () {
    updateModel(ModelUpdate.UpdateInitial);
    handlePageVisibilty();
});
