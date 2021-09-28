import Chokidar from 'chokidar'
import path from 'path'
import { spawn } from 'child_process'
import fs from 'fs'

console.dir(fs.readdirSync(path.resolve('../../www-workspaces')));

const watcher = Chokidar.watch(path.resolve('../../www-workspaces'));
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
   const deploy = spawn(path.resolve('./deploy.sh'))
   deploy.stdout.on('data', data => {
      console.log(data.toString('utf8'));
   })
   deploy.stderr.on('data', data => {
      copying = false;
      console.error(data.toString('utf8'));
   })
   deploy.on('close', () => {
      copying = false;
      console.log('done');
   })
}

watcher.on('add', execCopy);
watcher.on('change', execCopy);
watcher.on('unlink', execCopy);
