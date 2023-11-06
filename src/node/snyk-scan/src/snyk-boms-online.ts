import { SNYK_API_VERSION, SNYK_ORG_ID } from './preflight'
import { paths } from './snyk.schema'

type SnykProject = NonNullable<paths['/orgs/{org_id}/projects']['get']['responses']['200']['content']['application/vnd.api+json']['data']>[number]

const ORG_ID = process.env[SNYK_ORG_ID] || '2953c1da-937d-4858-b126-bf8826e7c589'
// check for org id
if (!process.env[SNYK_ORG_ID]) {
  console.warn(`"${SNYK_ORG_ID}" environment variable SHOULD be defined (not empty) or passed to this process. Falling back to hard-coded value`)
}

const IGNORE_PATTERNS = [
  /^rstudio\/rstudio-ide-automation/,
  /Dockerfile\./
]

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
    throw Error('Could not load external projects')
  }

  try {
    const result = await response.json()
    return result.data
  } catch (err) {
    throw Error('Error parsing json from external projects response')
  }

}

(async () => {
  let externalProjectsOnline: SnykProject[] = []
  try {
    externalProjectsOnline = (await getExternalProjects()) || []
  } catch (_err) { }

  const targetSet = new Set<string>()
  const projects: SnykProject[] = externalProjectsOnline.filter(project => { 
    project.relationships?.target.data.id ? targetSet.add(project.relationships?.target.data.id) : ''
    return project.attributes.status === 'active' && !IGNORE_PATTERNS.some(pattern => pattern.test(project.attributes.name))
  } )

  console.dir(projects)



})()
