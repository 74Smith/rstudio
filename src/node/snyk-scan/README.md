## Snyk

In order for these scripts to function properly, Snyk CLI must first be installed with `npm`

```bash
npm install -g snyk
```

And, following that, Snyk must be authorized to use your Snyk account by first logging into Snyk via Okta, and then running

```bash
snyk auth
```

This will provide a single-use link that updates the internal credentials the Snyk CLI uses to make requests to their services.

Alternatively, you can log into your Snyk account and create a new API Token, and export that into your environment like so:

```bash
export SNYK_TOKEN=ffffffff-ffff-ffff-ffff-ffffffffffff
```

Test to make sure that Snyk is working by running a test in this directory

```bash
snyk test
```

If it is successful, then you should see output similar to the following in the console

```bash
Testing /home/user/Code/rstudio-pro/src/node/snyk-scan...

Organization:      rstudio-workbench
Package manager:   npm
Target file:       package-lock.json
Project name:      snyk-scan
Open source:       no
Project path:      /home/user/Code/rstudio-pro/src/node/snyk-scan
Licenses:          enabled

✔ Tested /home/user/Code/rstudio-pro/src/node/snyk-scan for known issues, no vulnerable paths found.
```

## Installation

Run 

```bash
npm install
``` 

or 

```bash 
npm ci
``` 

to install the necessary dependencies for this project.

## Running

Note: both of these scripts will attempt to install and compile nginx at the root of the repo for scanning.

Run

```bash
npm run start
```

To run the Snyk test script. This will loop through all the managed projects and unmanaged dependencies and run tests on them. The output is printed to the console. To run the monitor script, which will upload the results to the Snyk account, run

```bash
npm run monitor
```

## Updating Projects and Dependencies

The managed projects are listed in `src/managed-projects.ts`. Any time we need to add a project that is included in the set of [managed project types](https://docs.snyk.io/scan-application-code/snyk-open-source/snyk-open-source-supported-languages-and-package-managers), then this list should be updated with the path _relative to the root of the pro repo._

The unmanaged dependencies are listed in `src/unmanaged-dependencies.ts`, and should be updated whenever we update any of their versions, if we introduce new deps, remove old ones, or change their paths. As of now (April 14, 2023), Snyk's unmanaged database does not contain scans for all of our external C++ dependencies yet, which is why some are commented out. If we add a new dependency that does not scan, then make sure to comment on why it will not scan, and whether it may already have vulnerabilities found by another service.

## BOM Schema

The schema for the SBOMs comes from this source: https://cyclonedx.org/schema/bom-1.4.schema.json

A script runs post-install that pulls from this URL, prepares the data for the converter (by removing two external deps that we can't handle), and then writing the output to the `./src` folder.

If you need to run this again:

```bash
npm run build-bom-schema
```
