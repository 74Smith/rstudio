# Release Automation Scripts

The items in this directory were originally authored by the [Connect team](https://github.com/rstudio/connect/tree/main/scripts/release) and have been adapted for IDE/Workbench needs.

## Setup

The scripts are in the `scripts/release` directory. They require some credentials, which can come from environment variables or from a file named `release.env` which you can create in the same directory.

1. A GitHub personal access token. You can create this [here](https://github.com/settings/tokens) and it requires the following scopes: `admin:repo_hook`, `repo`. GitHub tokens expire; you will need to occasionally update this token.
  - Note: IDE team doesn't use GitHub workflows, so the preflight `webhook` scope check has been removed. If we move to them later we'll want to add it back.
  - Enable the SSO authentication after creating it. The token will have a "Configure SSO" option and requires authorizing for the `rstudio` organization.
2. Your Jenkins username, which is your Posit email address.
3. A Jenkins token. Go to Jenkins, click your username in the upper right, then click Configure on the left.

Your `scripts/release/release.env` file should resemble this example:

```bash
JENKINS_USERNAME=your.name@posit.co
JENKINS_TOKEN=[redacted]
GITHUB_TOKEN=[redacted]
```

The `scripts/release/release.env` file is in `.gitignore` so you cannot accidentally commit it.

## Running the release script

If you want the release script to tag and escrow the release for you, you'll need to give it the open source and pro commits the release binaries were built from. The easiest way to get these is by looking at the build on the dailies page. Open source binaries will list the open source commit, and pro binaries will list the pro commit. They will not be the same commit hash. If you give the script a hash that doesn't match the version you're releasing, it will tell you once you get to the tagging step.

Before running the release script, be sure to update the list of platforms in the `build-deploy` [script](https://github.com/rstudio/rstudio-ext/blob/main/ec2/build-deploy) if any were added or dropped for this release.

This is required before running the release script, as the first step triggers the `stable-builds-deploy` [pipeline](https://build.posit.it/job/IDE/job/stable-build-deploy/), which promotes the listed binaries. If a platform is missing from the `build-deploy` script, it won't be copied over to the release bucket.

Once the `build-deploy` script is confirmed up to date, run the release script:

1. Check out the latest main branch of the `rstudio-pro` repo.

2. Run the release preflight to confirm your credentials. If any check fails, review the setup instructions.

    ```bash
    cd scripts/release
    just preflight
    ```

3. Run the release publishing script:

    ```bash
    just publish {RELEASE} {FLOWER-NAME} --os_tag_commit <open source commit hash> --pro_tag_commit <pro commit hash>
    ```

    Where:

    - `RELEASE` is the release number to build, e.g. 2023.03.0+386.pro1
    - `FLOWER-NAME` is the release flower code name, e.g. cherry-blossom
    - `os_tag_commit` the commit hash the open source binaries were built from
    - `pro_tag_commit` the commit hash the pro binaries were built wrong

    Using the example args above:

    ```bash
    just publish 2023.03.0+386.pro1 cherry-blossom
    ```

The publish script will push the latest download files and docs and open several PRs that you need to merge and possibly add changes to (i.e., if support for certain platforms has been added/dropped). The PR descriptions will include details on what you should review, and possibly need to add.

The script waits until you merge the PRs before continuing. After the script detects that the PRs have been merged, it will trigger the `deploy-downloads` Jenkins job to rebuild the site metadata (`downloads.json`).

Read more about the script and its step below.

## Handling Problems

The `publish` script accepts a `--help` option, which gives additional information and usage instructions.

```bash
just publish --help
```

If any of the publish steps fail, the script will exit. You can restart it at the failed step using the `--step` parameter:

```bash
just publish {RELEASE} {FLOWER_NAME} --step {STEP}
```

Where `STEP` is the integer step number from the output of the previous run.

Please do not re-run successful steps or skip failed steps.

## Resetting Script Progress / Undoing a Release

If you need to restart the release process completely, or revert any published changes:

You can `ctl-c` at any time to stop the script. The local state will remain until you run the `just clean` target, which will remove the `script/release/tmp` and `script/release/env` directories, giving the script a clean state to restart with. The repos are cloned into the `tmp` directory, so once you've stopped the script you can still `cd` into them and poke around or continue manually if needed.

Depending on what steps of the script have completed, you will also need to:

- If the script has opened any PRs, you will have to manually close those and delete any remote branches (necessary if you want to re-run the script from the beginning or from that step, as the script will want to use the same branch name assuming the same args are passed).
- If the PRs have already been merged, you'd need to revert those.
- If the script has triggered any Jenkins jobs, you will have to manually abort those. If the desire is to revert to a "pre-release" state, and the Jenkins job(s) already completed, they will need to be re-run with the "pre-release" parameters.

## Reference: Publishing Steps

The publish script performs the following steps:

- Triggers the `stable-build-deploy` [Jenkins pipeline](https://build.posit.it/job/IDE/job/stable-build-deploy/). This updates the `current.ver` in our s3 buckets and copies over the binaries to the release buckets.
- Opens a PR in [rstudio/rstudio-com](https://github.com/rstudio/rstudio-com) to bump the IDE version used when generating the `downloads.json` file (used by the public web site).
- Waits for the PR to be merged.
- Triggers the `deploy-downloads` [Jenkins pipeline](https://build.posit.it/job/sites/job/rstudio.com/job/deploy-downloads.json/). This causes the `downloads.json` to be rebuilt, updating the download pages on the public site. This step triggers a dry run of the pipeline first, to validate the new `downloads.json` file. If successful, it re-runs to deploy the new file.
- Opens a PR against the release branch in the open source repo to update the release notes. This inserts the contents of the versioned NEWS file (i.e., `version/news/NEWS-{release_version}-{flower_name}.md`) into the release notes file at `docs/news/index.qmd` and updates the headers with the release version and flower name.
- Opens a PR in the [rstudio/docs.rstudio.com](https://github.com/rstudio/docs.rstudio.com) repo to bump to docs version, update the version in the installation code snippets, adds a listing to the Previous Versions page.
- Opens a PR in the [rstudio/rstudio-pro](https://github.com/rstudio/rstudio-pro) repo to add an Upgrade procedures section for this release in the admin guide, and update the Slurm Integration article.
- Opens a PR in [rstudio/aws-main](https://github.com/rstudio/aws-main) to add the release version to the `download2_redirects.json` file used to redirect the install URLs. 
- Opens a PR in [rstudio/latest-builds](https://github.com/rstudio/latest-builds) to add the release to the releases page.
- Tags the open source and pro repos at the git commit hashes provided as arguments to the release scripts and pushes them to the repos
- Triggers the `escrow` [Jenkins pipelins](https://build.posit.it/job/IDE/job/rstudio-pro-escrow/).
- Waits for the docs PRs to be merged.
- Once the docs PRs have all been merged, triggers the [Jenkins job](https://build.posit.it/job/IDE/job/docs-pipeline/) to promote the docs.
- Wait for remaining PRs to be merged.
