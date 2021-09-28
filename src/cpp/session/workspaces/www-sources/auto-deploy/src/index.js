"use strict";
var __importDefault = (this && this.__importDefault) || function (mod) {
    return (mod && mod.__esModule) ? mod : { "default": mod };
};
Object.defineProperty(exports, "__esModule", { value: true });
const chokidar_1 = __importDefault(require("chokidar"));
const path_1 = __importDefault(require("path"));
const child_process_1 = require("child_process");
const fs_1 = __importDefault(require("fs"));
console.dir(fs_1.default.readdirSync(path_1.default.resolve('../../www-workspaces')));
const watcher = chokidar_1.default.watch(path_1.default.resolve('../../www-workspaces'));
console.log('watching for changes');
// add file events
let copying = false;
const execCopy = () => {
    if (copying) {
        return;
    }
    copying = true;
    let hash = "";
    for (let a = 0; a < 12; a++) {
        hash += Math.floor(Math.random() * 255)
            .toString(16)
            .padStart(2, '0')
            .toUpperCase();
    }
    console.log(`${hash} detected change, copying...`);
    const deploy = (0, child_process_1.spawn)(path_1.default.resolve('./deploy.sh'));
    deploy.stdout.on('data', data => {
        console.log(data.toString('utf8'));
    });
    deploy.stderr.on('data', data => {
        copying = false;
        console.error(data.toString('utf8'));
    });
    deploy.on('close', () => {
        copying = false;
        console.log('done');
    });
};
watcher.on('add', execCopy);
watcher.on('change', execCopy);
watcher.on('unlink', execCopy);
