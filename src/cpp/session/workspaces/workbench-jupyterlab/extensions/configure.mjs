import { promises as fsp } from 'fs';


const RSW_EXT_VERSION = process.env.RSW_EXT_VERSION || '99.9.9';

if (process.env.RSW_EXT_VERSION) {
  console.log(`using version "${RSW_EXT_VERSION}"`);
} else {
  console.log(`no version specified, resetting to default "${RSW_EXT_VERSION}"`);
}

const packageFile = await fsp.readFile('./package.json');

try {
  const packageJson = JSON.parse(packageFile);
  packageJson.version = RSW_EXT_VERSION;

  await fsp.writeFile('./package.json', JSON.stringify(packageJson, null, 2));
  console.log(`\x1B[;32mconfigured package file with version "${RSW_EXT_VERSION}"\x1B[;m`);
} catch (err) {
  console.error(err);
}

