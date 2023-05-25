import { resolve as resolvePath } from 'path'
import { spawn } from 'child_process'
import { MANAGED_PROJECTS } from './managed-projects'
import { rootPath, FILTERED_DEPENDENCIES, SBOM_TYPE, checkForSnyk, createEmptyBom, BOM } from './preflight'
import { Dependency } from './bom.schema'
import { writeFileSync } from 'fs'

function findRoot(bom: BOM, forDep: string): [] | [ string, number, Dependency ] {
    // find the "root dependency" from the "component" in the metadata
    // the bom-ref from that component will go into the root node's "dependsOn" list
    const bomRootName = bom.metadata?.component?.['bom-ref'] || ''
    if (!bomRootName) { 
      console.error(`skipping bom for "${forDep}" because it has no "component" metadata`)
      return []
    }

    const bomRootIndex = bom.dependencies.findIndex(bomDep => bomDep.ref === bomRootName)
    if (bomRootIndex === -1) {
      console.error(`skipping bom for "${forDep}" because boom root was not found`)
      return []
    }

    const bomRoot = bom.dependencies[bomRootIndex]
    return [ bomRootName, bomRootIndex, bomRoot ]
}

(async () => {

  // check for the snyk tool
  await checkForSnyk()

  // monotonically increasing dependency index for uniqueness
  let depIndex = 1

  const managedBoms = await Promise.all<BOM>(MANAGED_PROJECTS.map(project => new Promise(resolve => {
    const resolvedDirectory = resolvePath(rootPath, project.path)
    console.info(`creating bom for: "${project.name}"`)
    const proc = spawn('snyk', [ 'sbom', `--format=${SBOM_TYPE}`, resolvedDirectory ])
    
    let buffer = ''
    proc.stdout.on('data', (chunk: Buffer) => {
      buffer += chunk.toString('utf8') 
    })
    proc.on('close', () => {
      console.info(`created bom for: "${project.name}"`)
      resolve(JSON.parse(buffer))
    })
  })))

  const completeBom = createEmptyBom()

  // add a manual root node here for all of the subprojects to count as dependencies
  const rootDependency: Required<Dependency> = {
    ref: completeBom.metadata.component['bom-ref'],
    dependsOn: [ ]
  }
  completeBom.dependencies.push(rootDependency)

  for (const [ b, bom ] of managedBoms.entries()) {
    const dep = MANAGED_PROJECTS[b]
    // find the "root dependency" from the "component" in the metadata
    // the bom-ref from that component will go into the root node's "dependsOn" list
    const [ , , bomRoot ] = findRoot(bom, dep.name)
    if (!bomRoot) { continue }

    // the roots here need a prefix, but otherwise the name is automatically generated
    rootDependency.dependsOn.push(`${depIndex}-${bomRoot.ref}`)

    // rename everything in the dependsOns to match the rename we do in the next step
    for (const bomDep of bom.dependencies) {
      bomDep.dependsOn = bomDep.dependsOn || []
      for (const [ n, name ] of bomDep.dependsOn.entries()) {
        bomDep.dependsOn[n] = `${depIndex}-${name}`
      }
    }

    // rename
    Array.prototype.push.apply(completeBom.dependencies, bom.dependencies.map(dep => { return { ...dep, ref: `${depIndex}-${dep.ref}` } }))
    Array.prototype.push.apply(completeBom.components, bom.components.map(comp => { return  { ...comp, 'bom-ref': `${depIndex}-${comp['bom-ref']}` } }))
    depIndex++
  }

  const unmanagedBoms = await Promise.all<BOM>(FILTERED_DEPENDENCIES.map(dependency => new Promise(resolve => {
    const resolvedDirectory = resolvePath(rootPath, dependency.path)
    console.info(`creating bom for: "${dependency.name}"`)
    const proc = spawn('snyk', [ 'sbom', `--format=${SBOM_TYPE}`, '--unmanaged', resolvedDirectory])

    let buffer = ''
    proc.stdout.on('data', (chunk: Buffer) => {
      buffer += chunk.toString('utf8') 
    })
    proc.on('close', () => {
      console.info(`created bom for: "${dependency.name}"`)
      resolve(JSON.parse(buffer))
    })
  })))

  for (const [ b, bom ] of unmanagedBoms.entries()) {
    const dep = FILTERED_DEPENDENCIES[b]

    // find the "root dependency" from the "component" in the metadata
    const [ , bomRootIndex , bomRoot ] = findRoot(bom, dep.name)
    if (!bomRoot || typeof bomRootIndex !== 'number') { continue }

    // copy the list of items (which is 1) from the bomRoot's dependsOn to the 
    // rootNode's dependsOn list
    Array.prototype.push.apply(rootDependency.dependsOn, (bomRoot.dependsOn || []).map(ref => `${depIndex}-${ref}`))

    // strip off the bomRoot
    bom.dependencies.splice(bomRootIndex, 1)

    // rename
    Array.prototype.push.apply(completeBom.dependencies, bom.dependencies.map(dep => { return { ...dep, ref: `${depIndex}-${dep.ref}` } }))
    Array.prototype.push.apply(completeBom.components, bom.components.map(comp => { return  { ...comp, 'bom-ref': `${depIndex}-${comp['bom-ref']}` } }))
    depIndex++
  }

  console.log('writing combined SBOM file')
  const outputPath = resolvePath(__dirname, '../SBOM.json')
  writeFileSync(outputPath, JSON.stringify(completeBom, null, 2))

  console.log(`file written to "${outputPath}"`)

  process.exit(0)

})()
