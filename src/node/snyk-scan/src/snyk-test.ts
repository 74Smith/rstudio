import { resolve as resolvePath } from 'path'
import { existsSync } from 'fs'
import { spawn, exec } from 'child_process'
import { MANAGED_PROJECTS } from './managed-projects'
import { UNMANAGED_DEPENDENCIES } from './unmanaged-dependencies'

const rootPath = resolvePath(__dirname, '../../../../')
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

  const results = await Promise.all<ReturnType<JSON['parse']>>(MANAGED_PROJECTS.map(project => new Promise(resolve => {
    const resolvedDirectory = resolvePath(rootPath, project.path)
    console.info(`scanning: "${project.name}"`)
    const proc = spawn('snyk', [ 'test', '--json', resolvedDirectory ])
    
    let buffer = ''
    proc.stdout.on('data', (chunk: Buffer) => {
      buffer += chunk.toString('utf8') 
    })
    proc.on('close', () => {
      console.info(`scanned: "${project.name}"`)
      resolve(JSON.parse(buffer))
    })
  })))

  const messages: [ boolean, string ][] = []
  let hasErrors = false
  for (const [ r, result ] of results.entries()) {
    const project = MANAGED_PROJECTS[r]

    if (typeof result['vulnerabilities'] === 'undefined') {
      console.error('invalid format')
      console.error(result)
    }

    const vulnCount = result['vulnerabilities'].length
    if(vulnCount) {
      messages.push([ true, `\x1B[;31m× ${project.name} has ${vulnCount} vulnerabilities\x1B[;m` ])
      hasErrors = true
      continue
    }
    messages.push([ false, `\x1b[;32m✓ ${project.name} has no vulnerabilities\x1B[;m` ])
  }

  // UNMANAGED CPP DEPENDENCIES

  const unmanagedResults = await Promise.all<ReturnType<JSON['parse']>>(UNMANAGED_DEPENDENCIES.map(dependency => new Promise(resolve => {
    const resolvedDirectory = resolvePath(rootPath, dependency.path)
    console.info(`scanning: "${dependency.name}"`)
    const proc = spawn('snyk', [ 'test', '--unmanaged', '--detection-depth=8', '--project-name='+dependency.name, '--json', resolvedDirectory ])

    let buffer = ''
    proc.stdout.on('data', (chunk: Buffer) => {
      buffer += chunk.toString('utf8') 
    })
    proc.on('close', () => {
      console.info(`scanned: "${dependency.name}"`)
      resolve(JSON.parse(buffer))
    })
  })))

  for (const [ i, unmanagedResult ] of unmanagedResults.entries()) {
    for(const [ j, unmanagedDep ] of unmanagedResult.entries()) {
      const dep = UNMANAGED_DEPENDENCIES[i]
      
      if (typeof unmanagedDep['vulnerabilities'] === 'undefined') {
        console.error('invalid format')
        console.error(unmanagedResult)
      }

      const vulnCount = unmanagedDep['vulnerabilities'].length
      if(unmanagedDep.dependencyCount < 1) {
        messages.push([ true, `\x1B[;31m× Scan of ${dep.name} at ${dep.path} found no dependencies \x1B[;m` ])
      }
      if(vulnCount) {
        messages.push([ true, `\x1B[;31m× ${dep.name} has ${vulnCount} vulnerabilities\x1B[;m` ])
        hasErrors = true
        continue
      }
      messages.push([ false, `\x1b[;32m✓ ${dep.name} has no vulnerabilities\x1B[;m` ])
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
