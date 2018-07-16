class LimitInput {
    constructor(input, hint, limit, units) {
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
        this.input.className = "form-control";
        this.hint.className = "form-text text-muted";
        if (typeof this.limit.maxValue === "string") {
            this.hint.innerText = "Maximum " + this.formatNumber(this.limit.maxValue) + " " + this.units;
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
        let num = Number.parseFloat(value);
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
}
class LauncherControl {
    make() {
        let host = document.createElement('div');
        host.className = "form-group";
        let label = document.createElement('label');
        label.className = "col-sm-3 control-label";
        label.innerText = this.label();
        host.appendChild(label);
        let col = document.createElement('div');
        col.className = "col-sm-6";
        let group = document.createElement('div');
        group.className = "input-group";
        col.appendChild(group);
        host.appendChild(col);
        this.create(col, group);
        return host;
    }
}
class QueueControl extends LauncherControl {
    constructor(queues) {
        super();
        this.queues = queues;
    }
    create(column, group) {
        this.select = document.createElement('select');
        this.select.className = "form-control";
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
    label() {
        return "Queue";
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
        this.select.className = "form-control";
        let def = document.createElement('option');
        def.value = "";
        def.text = "Default";
        this.select.add(def);
        for (let val of this.images) {
            let option = document.createElement('option');
            option.value = val;
            option.text = val;
            if (val === this.defaultImage) {
                option.selected = true;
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
        this.input.className = "form-control";
        this.group.appendChild(this.input);
        if (this.images && this.images.length > 0) {
            let more = document.createElement('a');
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
        else if (this.input)
            return this.input.value.trim();
        else if (this.fixed)
            return this.fixed;
        return "";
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
            select.className = "form-control";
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
            this.input.className = "form-control";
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
            name: name,
            value: val
        };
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
        let input = document.createElement('input');
        input.type = "text";
        input.className = "form-control";
        group.appendChild(input);
        if (units !== "") {
            let unitLabel = document.createElement('div');
            unitLabel.innerText = units;
            unitLabel.className = "input-group-addon";
            group.appendChild(unitLabel);
        }
        let hint = document.createElement('small');
        column.appendChild(hint);
        this.input = new LimitInput(input, hint, this.limit, units);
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
            if (cluster.name === info.default_cluster) {
                option.selected = true;
            }
            this.cluster.add(option);
        }
        this.cluster.addEventListener("change", (evt) => {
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
    hasCollection(collection) {
        return typeof collection !== "undefined" &&
            collection !== null &&
            collection.length > 0;
    }
    showClusterOptions(index) {
        this.options.innerHTML = "";
        this.limits = new Array();
        this.constraints = new Array();
        let cluster = this.info.clusters[index];
        if (!this.hasCollection(cluster.resourceLimits) &&
            !this.hasCollection(cluster.placementConstraints) &&
            !this.hasCollection(cluster.queues) &&
            !this.hasCollection(cluster.images)) {
            return;
        }
        let legend = document.createElement('legend');
        legend.innerText = 'Options';
        legend.className = 'options';
        this.options.appendChild(legend);
        if (this.hasCollection(cluster.resourceLimits)) {
            for (let limit of cluster.resourceLimits) {
                let control = new ResourceControl(limit);
                this.limits.push(control);
                this.options.appendChild(control.make());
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
                this.options.appendChild(control.make());
            }
        }
        if (this.hasCollection(cluster.queues)) {
            let control = new QueueControl(cluster.queues);
            this.queue = control;
            this.options.appendChild(control.make());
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
            this.options.appendChild(control.make());
        }
    }
    getLaunchSpec() {
        let spec = {};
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
        return spec;
    }
}
function launcherUi(host) {
    let ui = new LauncherUI(host);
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
class Formatter {
    constructor() {
        let canvas = document.createElement("canvas");
        this.ctx = canvas.getContext("2d");
    }
    formatPath(path, font, width) {
        this.ctx.font = font;
        let measuredWidth = this.ctx.measureText(path).width;
        let parts = path.split("/");
        let ellipsis = 0;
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
    }
    formatTime(ms, inSeconds) {
        let now = new Date();
        let then = new Date(inSeconds ? ms * 1000 : ms);
        if (then.toLocaleDateString() === now.toLocaleDateString())
            return then.toLocaleTimeString();
        else
            return then.toLocaleDateString();
    }
    formatToday(ms) {
        let now = new Date();
        let then = new Date(ms);
        if (then.toLocaleDateString() === now.toLocaleDateString())
            return true;
        else
            return false;
    }
    formatSize(bytes) {
        let labels = ["B", "KB", "MB", "GB", "TB", "PB"];
        let i = 0, divisor = 1;
        for (; (bytes / divisor) > 1024 && i < labels.length; i++)
            divisor *= 1024;
        return Math.round(bytes / divisor) + " " + labels[i];
    }
    apply(model, key, inputKey, outputKey, fun, args) {
        for (let i = 0; i < model[key].length; i++) {
            if (model[key][i][inputKey]) {
                model[key][i][outputKey] = fun.apply(this, [model[key][i][inputKey]].concat(args));
            }
        }
    }
}
class DisplayModel {
    constructor(model) {
        for (let i = 0; i < model.sessions.length; i++) {
            model.sessions[i].idle = model.sessions[i].running &&
                !model.sessions[i].executing;
            if (model.sessions[i].display_name === "~") {
                model.sessions[i].display_name = "(Home)";
            }
        }
        for (let i = 0; i < model.shared_projects.length; i++) {
            let project = model.shared_projects[i];
            let inMru = false;
            for (let j = 0; j < model.projects.length; j++) {
                if (model.projects[j].id === project.project_id) {
                    model.projects[j].is_shared = true;
                    inMru = true;
                    break;
                }
            }
            if (inMru)
                continue;
            let projectName = project.project_dir.substring(project.project_dir.lastIndexOf("/") + 1);
            let lastUsed = project.shared_at;
            if (project.share_times) {
                for (let j = 0; j < project.share_times.length; j++) {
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
                is_shared: true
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
        let widthThresholds = [
            [1200, 275, 200],
            [992, 225, 155,],
            [768, 275, 110]
        ];
        let pathFont = "12px 'Lucida Sans', 'DejaVu Sans', 'Lucida Grande', " +
            "'Segoe UI', Verdana, Helvetica, sans-serif";
        for (let i = 0; i < widthThresholds.length; i++) {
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
        for (let i = 0; i < model.recently_published.length; i++) {
            let published = model.recently_published[i];
            let ext = published.appPath.substring(published.appPath.lastIndexOf(".") + 1);
            if (ext === "R" || ext === "r" || ext.length > 4) {
                model.published_apps.push(published);
            }
            else {
                model.published_reports.push(published);
            }
        }
        model.jobs = model.jobs.filter(job => {
            for (let session of model.sessions) {
                for (let tag of job.tags) {
                    if (tag === session.id) {
                        session.job_status = job.status;
                        return true;
                    }
                }
                return true;
            }
        });
        model.has_sessions = model.sessions.length > 0;
        model.has_projects = model.projects.length > 0;
        model.has_apps = model.published_apps.length > 0;
        model.has_reports = model.published_reports.length > 0;
        model.has_published = model.has_apps || model.has_reports;
        model.short_commit = model.commit.substr(0, 8);
        this.model = model;
    }
}
DisplayModel.formatter = new Formatter();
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
    function setSessionHighlight(href, highlight) {
        let idx = href.lastIndexOf("?");
        if (idx > 0)
            href = href.substr(0, idx);
        let matching = $("div[data-project-url='" + href + "']");
        if (highlight)
            matching.addClass("hijack");
        else
            matching.removeClass("hijack");
    }
    $(".project-link").mouseover(function (evt) {
        let link = evt.target;
        setSessionHighlight(link.href, true);
    });
    $(".project-link").mouseout(function (evt) {
        let link = evt.target;
        setSessionHighlight(link.href, false);
    });
}
let modelXHR = null;
function cancelActiveUpdate() {
    if (modelXHR !== null) {
        modelXHR.abort();
        modelXHR = null;
    }
}
let hidden, visibilityChange;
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
let display;
function updateModel() {
    cancelActiveUpdate();
    let timestamp = 0;
    if (display && display.model) {
        timestamp = display.model.timestamp;
    }
    modelXHR = $.ajax("model?timestamp=" + timestamp, {
        success: function (model) {
            display = new DisplayModel(model);
            let checkedBoxes = selectedSessionBoxes();
            let modalShown = ($("#launcher-modal").data('bs.modal') || {}).isShown ||
                ($("#session-tools-modal").data('bs.modal') || {}).isShown ||
                ($("#no-sessions-modal").data('bs.modal') || {}).isShown;
            if (!modalShown) {
                let template = $('#viewTemplate').html();
                let html = Mustache.to_html(template, display.model);
                $('#view').html(html);
                for (let i = 0; i < checkedBoxes.length; ++i) {
                    let checkBox = sessionBox(checkedBoxes[i].value);
                    if (checkBox) {
                        checkBox.checked = true;
                    }
                }
                syncSelectAll();
                opacityChangedSessions.forEach(function (session) {
                    let checkBox = sessionBox(session);
                    if (checkBox) {
                        let parent = checkBox.parentElement;
                        parent.style.opacity = "0.5";
                    }
                });
                if (display.model) {
                    opacityChangedSessions.forEach(function (session) {
                        for (let i = 0; i < model.sessions.length; ++i) {
                            let modelSession = model.sessions[i];
                            if (session === modelSession.id && !modelSession.running) {
                                let element = display.model.sessions.find(function (value) { return value.running; });
                                if (element) {
                                    let checkBox = sessionBox(session);
                                    if (checkBox) {
                                        checkBox.checked = false;
                                        let parent = checkBox.parentElement;
                                        parent.style.opacity = "1.0";
                                        opacityChangedSessions.delete(checkBox.value);
                                    }
                                }
                            }
                        }
                    });
                }
                initBehavior();
            }
            if (!pageIsHidden())
                updateModel();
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
                updateModel();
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
    let sessionIds = "";
    let filtered = false;
    let checkedBoxes = selectedSessionBoxes();
    for (let i = 0; i < checkedBoxes.length; ++i) {
        let sessionId = checkedBoxes[i].value;
        if (operation === "suspend") {
            let session = getSessionObject(sessionId);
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
let opacityChangedSessions = new Set();
function launchSession() {
    if (!display.model.spawner_sessions) {
        let request = $.ajax("new_session_url", {
            success: function (url) {
                window.location.href = url;
            },
            error: function (jqXHR, exception) {
                alert("Could not get new session URL.\n" +
                    jqXHR.statusText + ": " + exception);
            }
        });
        return;
    }
    let modal = $("#launcher-modal");
    let launcher = launcherUi(document.getElementById("launcher-modal-body"));
    modal.modal('show');
    $('#launcher-modal-ok').off();
    $('#launcher-modal-ok').on('click', evt => {
        let params = launcher.getLaunchSpec();
        if (params === null) {
            return;
        }
        modal.modal('hide');
        let request = $.ajax("new_session_url", {
            success: function (url) {
                $.ajax("spawner_rpc/launch_session", {
                    method: "POST",
                    data: JSON.stringify({
                        session_url: url,
                        username: display.model.username,
                        launch_parameters: params
                    }),
                    contentType: "application/json; charset=utf-8",
                    dataType: "json",
                    success: function (data) {
                        window.setTimeout(() => { window.location.href = url; }, 0);
                    },
                    error: function (jqXHR, exception) {
                        console.log("Could not launch new session.\n" +
                            jqXHR.statusText + ": " + exception);
                    }
                });
            },
            error: function (jqXHR, exception) {
                if (jqXHR.statusText !== "abort") {
                    alert("Could not allocate a new session.\n" +
                        jqXHR.statusText + ": " + exception);
                }
            }
        });
    });
}
function performSessionOperation(operation) {
    let ret = getSelectedSessions(operation);
    let selectedSessions = ret[0];
    let filtered = ret[1];
    let operationString = "";
    let operationTitle = "";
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
            let notificationString = "Please select at least one session to " + operationString + ".";
            document.getElementById('no-sessions-modal-text').innerText = notificationString;
            $('#no-sessions-modal').modal("show");
        }
        return;
    }
    let confirmationString = "Are you sure you want to " + operationString + " all of the selected R sessions? ";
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
        let checkedBoxes = selectedSessionBoxes();
        for (let i = 0; i < checkedBoxes.length; ++i) {
            let parentElement = checkedBoxes[i].parentElement;
            parentElement.style.opacity = "0.5";
            opacityChangedSessions.add(checkedBoxes[i].value);
        }
        window.setTimeout(function () {
            for (let i = 0; i < checkedBoxes.length; ++i) {
                let checkBox = sessionBox(checkedBoxes[i].value);
                if (checkBox) {
                    for (let j = 0; j < checkBox.parentElement.children.length; ++j) {
                        checkBox.parentElement.style.opacity = "1.0";
                    }
                }
                opacityChangedSessions.delete(checkedBoxes[i].value);
            }
        }, 30000);
        let request = $.ajax(operation + "_sessions?sessionIds=" + selectedSessions, {
            success: function () {
            },
            error: function (request, exception) {
                if (request.statusText !== "abort") {
                    let operationError = "";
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
let sessionToolsDisplay = undefined;
function setSessionToolsViewable(isViewable) {
    let sessionTools = document.getElementsByName("session-tools");
    if (isViewable) {
        for (let i = 0; i < sessionTools.length; ++i) {
            sessionTools[i].style.display = sessionToolsDisplay;
        }
    }
    else {
        for (let i = 0; i < sessionTools.length; ++i) {
            sessionToolsDisplay = sessionTools[i].style.display;
            sessionTools[i].style.display = 'none';
        }
    }
}
function applySelectAll() {
    let selected = $("#select-all").prop('checked');
    let sessions = allSessionBoxes();
    for (let i = 0; i < sessions.length; ++i) {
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
    let all = true;
    let sessions = allSessionBoxes();
    for (let i = 0; i < sessions.length; ++i) {
        if (!sessions[i].checked) {
            all = false;
            break;
        }
    }
    $("#select-all").prop('checked', all);
    return true;
}
$(document).ready(function () {
    updateModel();
    handlePageVisibilty();
});
