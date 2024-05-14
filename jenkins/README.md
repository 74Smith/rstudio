# Jenkinsfile Structure Explained

Here is a brief overview of the Jenkinsfiles in this directory. For more detailed information about the build system see our [Confluence page about the Jenkins build system](https://positpbc.atlassian.net/wiki/spaces/IDEWB/pages/282198198/IDE+and+Workbench+s+Automated+Build+System).

The `Jenkinsfile.*` files in this directory are used by Posit's Jenkins build system to build all our RStudio IDE, RStudio Server, Workbench, Session, and Monitor binaries across Windows, MacOS, and Linux. The Jenkinsfiles are used by one of 4 Jenkins job categories, namely:

- Dispatcher
- Builder
- Product
- Helper

Pictorially, the organization of these Jenkinsfiles and the Jobs in Jenkins that use them looks something like this:

![alt text](<JenkinsOverview.png>)

## Dispatchers

### Jenkinsfiles

- Jenkinsfile.hourly
- Jenkinsfile.daily
- Jenkinsfile.release

### Description

Dispatcher jobs are in charge of deciding _when_ a build should start. `Jenkinsfile.hourly` and `Jenkinsfile.daily` are for the `main` branch, and `Jenkinsfile.release` is for branches of previous product releases. Configuring which branches are associated with which Job/Jenkinsfile is done in Jenkins.

#### Jenkinsfile.hourly

`Jenkinsfile.hourly` is for triggering hourly builds, that is, a smaller subset of binaries that are built with `sccache` and are intended to quickly turn builds around after a commit to `main`. The Hourly Dispatcher is triggered by commits to `main`, but rate-limits hourly builds to no more than once per hour to reduce strain on the build system.

#### Jenkinsfile.daily

`Jenkinsfile.daily` is for triggering daily builds, the full suite of product binaries that are a full clean build (no caching from previous builds). The Daily Dispatcher is triggered by a timer (search for `cron` in `Jenkinsfile.daily`).

#### Jenkinsfile.release

`Jenkinsfile.release` is for triggering two types of builds for branches of previous product releases. A "daily" build that is a full product build of the branch, but only after a commit has been made to a release branch. These builds are rate-limited to build once per 24 hour period. The second type of build is a monthly build triggered by a timer (search for `cron` in `Jenkinsfile.release`). These builds are a sanity check that we can still build older release branches.

## Builder

### Jenkinsfiles

- Jenkinsfile.build

### Description

The Builder jobs are triggered by Dispatchers to do any necessary prepwork before the actual product builds begins. This includes things like

- Rebuild Docker images, if necessary
- Build Docs, if necessary
- Check if there were code changes that warrant starting a product build
- Create Sentry release

There are two Builder jobs: a Daily Builder, and an Hourly Builder. The Daily builder works with both the `main` and previous product release branches to start a daily product build. The Hourly Builder only works with the `main` branch to start an hourly product build. 

Both jobs use the same `Jenkinsfile.build` file. The reason they're two distinct jobs is so that the changelog between builds doesn't get consumed by an hourly build, making a subsequent daily build think that there are no changes worth building and abort the build.

## Product

### Jenkinsfiles

- Jenkinsfile.linux
- Jenkinsfile.macos
- Jenkinsfile.windows
- Jenkinsfile.session
- Jenkinsfile.monitor

### Description

Product jobs are the jobs that actually compile, test, and upload binaries. The `Jenkinsfile.linux/macos/windows` files build the RStudio IDE, Server, and Workbench binaries for each OS. The `Jenkinsfile.session/monitor` build the Session Complete package and Monitor binaries, respectively.

## Helper

### Jenkinsfiles

- Jenkinsfile.snyk
- Jenkinsfile.pull-request

### Description

These Jenkinsfiles are for helper jobs that run adjacent to the product build process, but are still related.

#### Jenkinsfile.snyk

This Jenkinsfile runs the Snyk Scan job periodically scanning the repo for vulnerabilities and exposed secrets.

#### Jenkinsfile.pull-request

This Jenkinsfile runs a quick build and test on a PR to verify that the code changes in the PR don't break the builds or the automated tests.