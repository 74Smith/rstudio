import { resolve as resolvePath } from 'path'
import { spawn } from 'child_process'
import { MANAGED_PROJECTS } from './managed-projects'
import { rootPath, FILTERED_DEPENDENCIES, checkForSnyk } from './preflight'

(async () => {

  // check for the snyk tool
  await checkForSnyk()

  const results = await Promise.all<ReturnType<JSON['parse']>>(MANAGED_PROJECTS.map(project => new Promise(resolve => {
    const resolvedDirectory = resolvePath(rootPath, project.path)
    console.info(`scanning: "${project.name}"`)
    const proc = spawn('snyk', [ 'test', '--json', resolvedDirectory ])
    
    let buffer = ''
    proc.stdout.on('data', (chunk: Buffer) => {
      buffer += chunk.toString('utf8') 
    })
    proc.on('close', () => {
      // if the buffer is not valid json, don't return anything
      const result = JSON.parse(buffer)
      if ('error' in result) {
        console.error(`error scanning ${project.name}: ${result.error}`)
      } else {
        console.info(`scanned: "${project.name}"`)
        resolve(result)
      }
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
  const unmanagedResults = await Promise.all<ReturnType<JSON['parse']>>(FILTERED_DEPENDENCIES.map(dependency => new Promise(resolve => {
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
    for(const unmanagedDep of unmanagedResult) {
      const dep = FILTERED_DEPENDENCIES[i]
      
      if (typeof unmanagedDep['vulnerabilities'] === 'undefined') {
        console.error('invalid format')
        console.error(unmanagedResult)
      }

      const vulnCount = unmanagedDep['vulnerabilities'].length
      if(unmanagedDep.dependencyCount < 1) {
        messages.push([ true, `\x1B[;33m? Scan of ${dep.name} at ${dep.path} found no dependencies \x1B[;m` ])
        continue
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
