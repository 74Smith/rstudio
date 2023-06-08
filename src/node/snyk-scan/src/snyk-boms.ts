import { resolve as resolvePath } from 'path'
import { spawn } from 'child_process'
import { MANAGED_PROJECTS } from './managed-projects'
import { rootPath, SBOM_TYPE, checkForSnyk, createEmptyBom, BOM } from './preflight'
import { EXTERNAL_REPOS } from './external-repos'
import { Component, Dependency } from './bom.schema'
import { readFileSync, writeFileSync } from 'fs'
import { UNMANAGED_DEPENDENCIES } from './unmanaged-dependencies'

// split up enabled and disabled dependencies, since the dsiabled ones need to be
// "manually" added to the sbom. Snyk won't generate boms for these, but they still
// exist as dependencies
const ENABLED_DEPENDENCIES = UNMANAGED_DEPENDENCIES.filter(dep => !dep.disabled)
const DISABLED_DEPENDENCIES = UNMANAGED_DEPENDENCIES.filter(dep => dep.disabled)

function workbenchVersion() {
  return readFileSync(resolvePath(rootPath, 'version/CALENDAR_VERSION'), { encoding: 'utf8' }).replace(/\n/, '')
}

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
  const completeBom = createEmptyBom()

  // use the calendar version file to notate this SBOM
  const calendarVersion = workbenchVersion()
  completeBom.metadata.component['bom-ref'] = `1-posit-workbench@${calendarVersion}`
  console.log(`workbench version: ${calendarVersion}`)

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

    // these also need to be added as component, otherwise they won't be visible in
    // the dependency graph
    const component: Component = {
      ...bom.metadata.component,
      'bom-ref': `${depIndex}-${bomRoot.ref}`,
      name: dep.name,
      type: 'application'
    }

    // rename any purls that are just "pkg:npm/package.json" since those are
    // likely to cause a name conflict -- they should be unique 
    // they should ACTUALLY be renamed in the package.json files themselves, but oh well
    if (component.purl === 'pkg:npm/package.json' ) {
      component.purl = `pkg:npm/${dep.name.toLowerCase().replace(/ /,'-')}@1.0.0`
    }

    completeBom.components.unshift(component)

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

  // append the external repos as components and dependencies for the overall bom
  // this may or may not be totally accurate, but it'll at least list them as present
  for (const externalRepo of EXTERNAL_REPOS) {
    const ref = `${depIndex}-${externalRepo.name}@${externalRepo.version}`
    completeBom.components.push({
      ...externalRepo,
      'bom-ref': ref 
    })
    rootDependency.dependsOn.push(`${depIndex}-${externalRepo.name}@${externalRepo.version}`)
    completeBom.dependencies.push({
      ref,
      dependsOn: []
    })
    depIndex++
  }

  const enabledBoms = await Promise.all<BOM>(ENABLED_DEPENDENCIES.map(dependency => new Promise(resolve => {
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

  for (const [ b, bom ] of enabledBoms.entries()) {
    const dep = ENABLED_DEPENDENCIES[b]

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

  // programmatically add the disabled deps, which don't have boms generated by snyk
  for (const dep of DISABLED_DEPENDENCIES) {
    const ref = `${depIndex}-${dep.name}@${dep.version}`

    // copy the list of items (which is 1) from the bomRoot's dependsOn to the 
    // rootNode's dependsOn list
    rootDependency.dependsOn.push(ref)

    // rename
    completeBom.dependencies.push({ ref, dependsOn: [] })
    completeBom.components.push({ name: dep.name, 'bom-ref': ref, type: 'library' })
    depIndex++
  }

  console.log('writing combined SBOM file')
  const outputPath = resolvePath(__dirname, '../SBOM.json')
  writeFileSync(outputPath, JSON.stringify(completeBom, null, 2))

  console.log(`file written to "${outputPath}"`)

  process.exit(0)

})()
