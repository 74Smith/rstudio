import { resolve as resolvePath } from 'path'
import { existsSync } from "fs"
import { exec } from 'child_process'

import { UNMANAGED_DEPENDENCIES } from './unmanaged-dependencies'

export const rootPath = resolvePath(__dirname, '../../../../')
export const SNYK_TOKEN = 'SNYK_TOKEN'

if (!existsSync(rootPath)) {
  console.error('Could not locate root path')
  process.exit(1)
}

// check for the auth environment variable
if (!process.env[SNYK_TOKEN]) {
  console.error(`"${SNYK_TOKEN}" environment variable must be defined (not empty) or passed to this process`)
  process.exit(1)
}

let attemptAllDependencies = false
if (process.env['ATTEMPT_ALL_UNMANAGED']) {
  console.info('attempting all unmanaged dependencies')
  attemptAllDependencies = !!process.env['ATTEMPT_ALL_UNMANAGED']
}

export const FILTERED_DEPENDENCIES = attemptAllDependencies ? UNMANAGED_DEPENDENCIES : UNMANAGED_DEPENDENCIES.filter(dependency => !dependency.disabled)

export async function checkForSnyk() {
  // check for the snyk tool
  try {
    const version = await new Promise((resolve, reject) => {
      exec('snyk version', (err, stdout) => {
        if (err) { reject (err); return } 
        resolve(stdout)
      })
    })
    console.log(`Snyk version: ${version}`)
  } catch (err) {
    console.log(err)
    process.exit(1)
  }
}
