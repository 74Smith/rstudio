import { resolve as resolvePath } from 'path'
import { spawn } from 'child_process'
import { MANAGED_PROJECTS } from './managed-projects'
import { rootPath, FILTERED_DEPENDENCIES, checkForSnyk } from './preflight'

(async () => {

  // check for the snyk tool
  await checkForSnyk()

  const results = await Promise.all<ReturnType<JSON['parse']>>(MANAGED_PROJECTS.map(project => new Promise(resolve => {
    const resolvedDirectory = resolvePath(rootPath, project.path)
    console.info(`uploading: "${project.name}"`)
    const proc = spawn('snyk', [ 'monitor', `--project-name=${project.name}`, '--json', resolvedDirectory ])
    
    let buffer = ''
    proc.stdout.on('data', (chunk: Buffer) => {
      buffer += chunk.toString('utf8') 
    })
    proc.on('close', () => {
      const result = JSON.parse(buffer)
      if ('error' in result) {
        console.error(`error monitoring ${project.name}: ${result.error}`)
      } else {
        console.info(`scanned: "${project.name}"`)
      }
      resolve(JSON.parse(buffer))
    })
  })))

  const messages: [ boolean, string ][] = []
  for (const [ r, result ] of results.entries()) {
    const project = MANAGED_PROJECTS[r]

    if (typeof result['ok'] === 'undefined') {
      console.error('invalid format')
      console.error(result)
      continue
    }

    const snapshotId = result['id']
    if(!snapshotId) { continue }
    messages.push([ true, `\x1B[;32m- ${project.name} project id: ${snapshotId}\x1B[;m` ])
  }

  const unmanagedResults = await Promise.all<ReturnType<JSON['parse']>>(FILTERED_DEPENDENCIES.map(dependency => new Promise(resolve => {
    const resolvedDirectory = resolvePath(rootPath, dependency.path)
    console.info(`uploading: "${dependency.name}"`)
    const proc = spawn('snyk', [ 'monitor', '--unmanaged', '--detection-depth=8', `--project-name=${dependency.name}`, '--json', resolvedDirectory ])

    let buffer = ''
    proc.stdout.on('data', (chunk: Buffer) => {
      buffer += chunk.toString('utf8') 
    })
    proc.on('close', () => {
      console.info(`scanned: "${dependency.name}"`)
      resolve(JSON.parse(buffer))
    })
  })))

  for (const [ s, unmanagedResult ] of unmanagedResults.entries()) {
    const dep = FILTERED_DEPENDENCIES[s]
    
    if (typeof unmanagedResult['ok'] === 'undefined') {
      console.error('invalid format')
      console.error(unmanagedResult)
    }

    const snapshotId = unmanagedResult['id']
    if(!snapshotId) { continue }

    messages.push([ true, `\x1B[;32m- ${dep.name} project id: ${snapshotId}\x1B[;m` ])
  }

  process.stdout.write('\n')

  console.log(messages.sort(([ a ], [ b ]) => {
    return ((a ? 1 : 0) < (b ? 1 : 0)) ? 1 : -1
  }).map(([ , msg ]) => msg).join('\n'))

  process.stdout.write('\n')

  process.exit(0)

})()
