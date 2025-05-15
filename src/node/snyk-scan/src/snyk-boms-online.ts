import { SNYK_API_VERSION, SNYK_ORG_ID, workbenchVersion, BOM, createEmptyBom, findRoot } from './preflight'
import { paths } from './snyk.schema'
import { resolve as resolvePath } from 'path'
// import fsp from 'fs/promises'
import { Component, Dependency } from './bom.schema'
import { writeFileSync } from 'fs'

// this is just how it be
// NonNullable is required otherwise both types are unioned with "undefined" and we don't want that
type SnykProject = NonNullable<paths['/orgs/{org_id}/projects']['get']['responses']['200']['content']['application/vnd.api+json']['data']>[number]
type ProjectsError = NonNullable<paths['/orgs/{org_id}/projects']['get']['responses']['404']['content']['application/vnd.api+json']>
type BomsError = NonNullable<paths['/orgs/{org_id}/projects/{project_id}/sbom']['get']['responses']['404']['content']['application/vnd.api+json']>

// check for org id env var
if (!process.env[SNYK_ORG_ID]) {
  console.error(`"${SNYK_ORG_ID}" environment variable MUST be defined (not empty) or passed to this process`)
  process.exit(1)
}

const ORG_ID = process.env[SNYK_ORG_ID]

const IGNORE_PATTERNS = [
  /^rstudio\/rstudio-ide-automation/,
  /Dockerfile\./
]

// create a function with a checked flag to avoid making the same request multiple times
const checkForSnykOrg = (() => {
  let checkResult: boolean | undefined = undefined
  return async () => {
    if (typeof checkResult !== 'undefined') {
      return checkResult
    }

    const params = new URLSearchParams({
      version: SNYK_API_VERSION
    })

    const response = await fetch(`https://api.snyk.io/rest/orgs/${ORG_ID}?${params.toString()}`, {
      headers: {
        'Content-Type': 'application/json',
        Authorization: `token ${process.env.SNYK_TOKEN}`
      }
    })

    if (response.status !== 200) {
      checkResult = false
    }

    try {
      await response.json()
      checkResult = true
    } catch (err) {
      checkResult = false
    }

    return checkResult
  }
})()

async function getExternalProjects() {
  if (!await checkForSnykOrg()) {
    throw Error(`snyk org "${ORG_ID}" not found`)
  }

  const params = new URLSearchParams({
    version: SNYK_API_VERSION,
    limit: '100'
  })


  const response = await fetch(`https://api.snyk.io/rest/orgs/${ORG_ID}/projects?${params.toString()}`, {
    headers: {
      'Content-Type': 'application/json',
      Authorization: `token ${process.env.SNYK_TOKEN}`
    }
  })

  if (response.status !== 200) {
    const error = await response.json() as ProjectsError
    throw Error(`Could not get projects\n${error.errors[0].detail}`)
  }

  try {
    const result = await response.json()
    return result.data as SnykProject[]
  } catch (err) {
    throw Error('Error parsing json from external projects response')
  }

}

async function getProjectBom(project: SnykProject) {
  if (!await checkForSnykOrg()) {
    throw Error(`snyk org "${ORG_ID}" not found`)
  }

  const params = new URLSearchParams({
    version: SNYK_API_VERSION,
    format: 'cyclonedx1.4+json'
  })


  const response = await fetch(`https://api.snyk.io/rest/orgs/${ORG_ID}/projects/${project.id}/sbom?${params.toString()}`, {
    headers: {
      'Content-Type': 'application/json',
      Authorization: `token ${process.env.SNYK_TOKEN}`
    }
  })

  if (response.status !== 200) {
    const error = await response.json() as BomsError
    throw Error(`Could not fetch sbom for "${project.attributes.name || project.id}"\n${error.errors[0].detail}`)
  }

  try {
    const result = await response.json()
    return result as BOM
  } catch (err) {
    throw Error(`Error parsing json from sbom response for "${project.attributes.name || project.id}"`)
  }
}

(async () => {
  let externalProjectsOnline: SnykProject[] = []
  try {
    externalProjectsOnline = (await getExternalProjects()) || []
  } catch (err) { 
    console.error(err)
  }

  if (!externalProjectsOnline.length) {
    console.error('No projects found. SBOM would be empty.')
    process.exit(1)
  }

  const targetSet = new Set<string>()
  const projects: SnykProject[] = externalProjectsOnline.filter(project => { 
    project.relationships?.target.data.id ? targetSet.add(project.relationships?.target.data.id) : ''
    return (
      project.attributes.status === 'active' && 
      ![ 'sast', 'dockerfile' ].includes(project.attributes.type.toLowerCase()) &&
      !IGNORE_PATTERNS.some(pattern => pattern.test(project.attributes.name))
    )
  } )

  const managedBoms: [ SnykProject, BOM ][] = []

  for (const project of projects) {
    try {
      console.log(`getting sbom for ${project.attributes.name || project.id}`)
      const sbom = await getProjectBom(project)
      console.log(`got sbom for ${project.attributes.name || project.id}\n`)
      managedBoms.push([ project, sbom ])
    } catch (err) {
      console.error(err)
    }
  }

  // monotonically increasing dependency index for uniqueness
  let depIndex = 1
  const completeBom = createEmptyBom()

  // use the calendar version file to notate this SBOM
  const calendarVersion = workbenchVersion()
  completeBom.metadata.component['bom-ref'] = `1-posit-workbench@${calendarVersion}`
  console.log(`workbench version: ${calendarVersion}`)

  console.log('merging boms')

  // add a manual root node here for all of the subprojects to count as dependencies
  const rootDependency: Required<Dependency> = {
    ref: completeBom.metadata.component['bom-ref'],
    dependsOn: [ ]
  }
  completeBom.dependencies.push(rootDependency)

  for (const [ dep, bom ] of managedBoms) {
    // find the "root dependency" from the "component" in the metadata
    // the bom-ref from that component will go into the root node's "dependsOn" list
    const [ , , bomRoot ] = findRoot(bom, dep.attributes.name)
    if (!bomRoot) { continue }

    // the roots here need a prefix, but otherwise the name is automatically generated
    rootDependency.dependsOn.push(`${depIndex}-${bomRoot.ref}`)

    // these also need to be added as component, otherwise they won't be visible in
    // the dependency graph
    const component: Component = {
      ...bom.metadata.component,
      'bom-ref': `${depIndex}-${bomRoot.ref}`,
      name: dep.attributes.name,
      type: 'application'
    }

    // rename any purls that are just "pkg:npm/package.json" since those are
    // likely to cause a name conflict -- they should be unique 
    // they should ACTUALLY be renamed in the package.json files themselves, but oh well
    if (component.purl === 'pkg:npm/package.json' ) {
      component.purl = `pkg:npm/${dep.attributes.name.toLowerCase().replace(/ /,'-')}@1.0.0`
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
    if (bom.dependencies?.length) {
      Array.prototype.push.apply(completeBom.dependencies, bom.dependencies.map(dep => { return { ...dep, ref: `${depIndex}-${dep.ref}` } }))
    }
    if (bom.components?.length) {
      Array.prototype.push.apply(completeBom.components, bom.components.map(comp => { return  { ...comp, 'bom-ref': `${depIndex}-${comp['bom-ref']}` } }))
    }
    depIndex++
  }

  console.log('writing combined SBOM file')
  const outputPath = resolvePath(__dirname, '../SBOM.json')
  writeFileSync(outputPath, JSON.stringify(completeBom, null, 2))

  console.log(`file written to "${outputPath}"`)

  process.exit(0)


})()

