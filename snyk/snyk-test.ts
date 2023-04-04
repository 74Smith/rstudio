import { resolve as resolvePath } from 'path'
import { existsSync } from 'fs'
import { spawn, exec } from 'child_process'
import { UNMANAGED_DEPENDENCIES } from "./unmanaged-dependencies";

console.log(__dirname)
const rootPath = resolvePath(__dirname, '../..')
console.log(rootPath)
const SNYK_TOKEN = 'SNYK_TOKEN'

if (!existsSync(rootPath)) {
  console.error('Could not locate root path')
  process.exit(1)
}

// check for the auth environment variable
if (!process.env[SNYK_TOKEN]) {
  console.error(`"${SNYK_TOKEN}" environment variable must be defined (not empty) or passed to this process`)
  process.exit(1)
}

(async () => {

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

  const results = await Promise.all<ReturnType<JSON['parse']>>(UNMANAGED_DEPENDENCIES.map(dependency => new Promise(resolve => {
    const resolvedDirectory = resolvePath(rootPath, dependency.path)
    console.info(`scanning: "${dependency.name}"`)
    const proc = spawn('snyk', [ 'test', '--unmanaged', '--detection-depth=8', '--json', resolvedDirectory ])

    let buffer = ''
    proc.stdout.on('data', (chunk: Buffer) => {
      buffer += chunk.toString('utf8') 
    })
    proc.on('close', () => {
      console.info(`scanned: "${dependency.name}"`)
      resolve(JSON.parse(buffer))
    })
  })))

  const messages: [ boolean, string ][] = []
  let hasErrors = false
  for (const [ r, result ] of results.entries()) {
    for(const [ s, depScan ] of result.entries()) {
      const scan = UNMANAGED_DEPENDENCIES[r]
      
      if (typeof depScan['vulnerabilities'] === 'undefined') {
        console.error('invalid format')
        console.error(result)
      }

      const vulnCount = depScan['vulnerabilities'].length
      if(depScan.dependencyCount < 1) {
        messages.push([ true, `\x1B[;31m× Scan of ${UNMANAGED_DEPENDENCIES[r].name} at ${UNMANAGED_DEPENDENCIES[r].path} found no dependencies \x1B[;m` ])
      }
      if(vulnCount) {
        messages.push([ true, `\x1B[;31m× ${UNMANAGED_DEPENDENCIES[r].name} has ${vulnCount} vulnerabilities\x1B[;m` ])
        hasErrors = true
        continue
      }
      messages.push([ false, `\x1b[;32m✓ ${UNMANAGED_DEPENDENCIES[r].name} has no vulnerabilities\x1B[;m` ])
    }
  }

  process.stdout.write('\n')

  console.log(messages.sort(([ a ], [ b ]) => {
    return ((a ? 1 : 0) < (b ? 1 : 0)) ? 1 : -1
  }).map(([ , msg ]) => msg).join('\n'))

  process.stdout.write('\n')

  if (hasErrors) {
    process.exit(1)
  }

  process.exit(0)

})()