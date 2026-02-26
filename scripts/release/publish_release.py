#!/usr/bin/env python3
import argparse
import os
import time
import yaml
import re

from datetime import date

import requests

from release_common import (
    clone_repo,
    checkout_branch,
    checkout_new_branch,
    commit_branch,
    file_version,
    flower_name_pretty,
    get_head_commit,
    github_html_url,
    insert_after,
    insert_before,
    run_jenkins_build,
    read_env_jenkins_token,
    read_env_jenkins_username,
    push_branch,
    open_draft_pr,
    os_tag_name,
    read_env_github_token,
    release_version_from_repo,
    release_branch,
    release_number,
    short_version,
    version_build_number,
    version_pro_number,
    LocalRepo,
    OutputWriter,
)

CI_POLL_INTERVAL = 10

# point to my fork for testing pushes, PRs, etc but change once done testing
#RSTUDIO_REPO = LocalRepo("skyeturriff/rstudio", "main")
#RSTUDIO_PRO_REPO = LocalRepo("skyeturriff/rstudio-pro", "main")
#RSTUDIO_DOCS_REPO = LocalRepo("skyeturriff/docs.rstudio.com", "main")
#RSTUDIO_DASH_COM_REPO = LocalRepo("skyeturriff/rstudio-com", "master")
#RSTUDIO_AWS_MAIN_REPO = LocalRepo("skyeturriff/aws-main", "main")
#RSTUDIO_LATEST_BUILDS_REPO = LocalRepo("skyeturriff/latest-builds", "main")

RSTUDIO_REPO = LocalRepo("rstudio/rstudio", "main")
RSTUDIO_PRO_REPO = LocalRepo("rstudio/rstudio-pro", "main")
RSTUDIO_DOCS_REPO = LocalRepo("rstudio/docs.rstudio.com", "main")
RSTUDIO_DASH_COM_REPO = LocalRepo("rstudio/rstudio-com", "master")
RSTUDIO_AWS_MAIN_REPO = LocalRepo("rstudio/aws-main", "main")
RSTUDIO_LATEST_BUILDS_REPO = LocalRepo("rstudio/latest-builds", "main")

RSTUDIO_RELEASE_NOTES_PATH = "docs/news/index.qmd"
RSTUDIO_NEWS_FILE_PATH_TEMPLATE="version/news/NEWS-{short_release}-{flower_name}.md"
RSTUDIO_NEWS_FILES = [RSTUDIO_RELEASE_NOTES_PATH]

DOCS_VARS_PATH = "_variables.yml"
DOCS_PREVIOUS_VERSIONS_PATH = "supported-versions/rstudio.md"
DOCS_FILES = [DOCS_VARS_PATH, DOCS_PREVIOUS_VERSIONS_PATH]

ADMIN_GUIDE_UPGRADE_PROCEDURES_PATH = "docs/server/admin/upgrade/upgrade.qmd"
ADMIN_GUIDE_SLURM_INTEGRATION_PATH = "docs/server/admin/integration/launcher-slurm.qmd"
ADMIN_GUIDE_FILES = [ADMIN_GUIDE_UPGRADE_PROCEDURES_PATH, ADMIN_GUIDE_SLURM_INTEGRATION_PATH]

DASH_COM_BUILDS_PATH = "data/builds.yaml"
DASH_COM_FILES = [DASH_COM_BUILDS_PATH]

AWS_MAIN_REDIRECTS_PATH = "download2_redirects.json"
AWS_MAIN_FILES = [AWS_MAIN_REDIRECTS_PATH]

RSTUDIO_LATEST_BUILDS_RELEASE_PATH_TEMPLATE="content/rstudio/{flower_name}/release/{release}.md"

# point to experimental jobs for testing change once done testing
#JENKINS_DEPLOY_DOWNLOADS_JOB="IDE/experiments/ReleaseAutomationTesting/deploy-downloads"
#JENKINS_STABLE_BUILD_DEPLOY_JOB="IDE/experiments/ReleaseAutomationTesting/stable-build-deploy"
#JENKINS_EXCROW_PRO_JOB="IDE/experiments/ReleaseAutomationTesting/rstudio-pro-escrow"
#JENKINS_PROMOTE_DOCS_JOB_TEMPLATE="IDE/experiments/ReleaseAutomationTesting/docs-pipeline/{release_branch}"

# https://build.posit.it/job/sites/job/rstudio.com/job/deploy-downloads.json/
JENKINS_DEPLOY_DOWNLOADS_JOB="Sites/rstudio.com/deploy-downloads.json"

# https://build.posit.it/job/IDE/job/stable-build-deploy/
JENKINS_STABLE_BUILD_DEPLOY_JOB="IDE/stable-build-deploy"

# https://build.posit.it/job/IDE/job/rstudio-pro-escrow/
JENKINS_EXCROW_PRO_JOB="IDE/rstudio-pro-escrow"

# https://build.posit.it/job/IDE/job/docs-pipeline/
JENKINS_PROMOTE_DOCS_JOB_TEMPLATE="IDE/docs-pipeline/{release_branch}"

# Not yet in use
#SLACK_CHANNELS = [CONNECT_BOTS_CHANNEL, CONNECT_CHANNEL, SUPPORT_CHANNEL]


# **********************************
# TEMPLATES
# **********************************


# rstudio/docs/news/index.qmd
RELEASE_NOTES_TEMPLATE = """
## {short_release} {{#rstudio-{short_release}}}

| **"{flower_name}"** | Date: {release_date}

{news}"""


# docs.rstudio.com/docs/supported-versions/rstudio.md
PREVIOUS_VERSIONS_TEMPLATE = """
### {short_release}

:::{{.callout-note}}
## Documentation
- [RStudio Desktop Pro Admin Guide](https://docs.posit.co/ide/desktop-pro/{short_release}/)
- [Posit Workbench Documentation](https://docs.posit.co/ide/server-pro/{short_release}/)
- [IDE - User Guide](https://docs.posit.co/ide/user/{short_release}/)
- [Release Notes](https://docs.posit.co/ide/news/#rstudio-{short_release})
:::

:::{{.callout-note appearance="simple" collapse="true"}}
## Installers
- [Installers](https://dailies.rstudio.com/version/{release}/)
:::
"""


# rstudio-pro/docs/server/upgrade/upgrade.qmd
ADMIN_GUIDE_UPGRADE_PROCEDURES_TEMPLATE = """::: {{.callout-note collapse="true" appearance="simple"}}
## {short_release}
<!--# Add upgrade steps here -->
:::

"""


# aws-main/download2_redirects.json
AWS_MAIN_TEMPLATE = """  {{
    "workbench_version": "{short_release}",
    "build_number": "{build_number}",
    "pro_number": "{pro_number}"
  }},
"""


LATEST_BUILDS_RELEASE_FILE_TEMPLATE = """
---
version: {release}
docs_version: {short_release}
date: {release_date}
type: release
---

https://docs.posit.co/ide/news/#rstudio-{short_release}
"""

RSTUDIO_PR_TEMPLATE = """
Update release notes for IDE / Workbench {release} release.

:warning: **Before converting from Draft PR:** :warning:

This change has been generated by the release script. Content is generated based on `version/news/NEWS-{short_release}-{flower_name}.md`. If this file was not in sync with Pro or did not include items from other sources (i.e. the vscode extension), then some items may be missing.  Please verify content/formatting is correct and make changes if necessary.
"""


# docs.rstudio.com/.github/pull_request_template.md"
DOCS_PR_TEMPLATE = """
## Intent

>Briefly describe what documentation update/issue this pull request resolves, or what new feature it introduces:

Updates for IDE / Workbench release {release}.

:warning: **Before converting from Draft PR:** :warning:

These changes have been generated by the release script. If you will be making additional changes (i.e. if updates are needed to the Requirements page, the installation code snippets, or if a non-templated change to the Upgrade or Previous Versions page is needed) please ensure these are verified locally.
- [ ] No additional changes were needed :arrow_right: Add reviewers and convert from Draft
- [ ] I made additional changes :arrow_right: Complete the Checklist below before adding reviewers and converting from Draft

#### Origin

- Source of the documentation update/request: IDE / Workbench release {release}
- Link to related GH issues:

#### Type of change

- [x] Product Release
    - (Changes needed to installation steps, upgrade steps, etc.)
- [ ] Release version bump
- [ ] Bug fix (non-breaking change which fixes an issue)
- [ ] Feature update (non-breaking change which adds documentation for new/updated functionality)
- [ ] Misc. *(If Misc., please add additional details below)*

>Misc. description:

### How has this been tested?

>How did you test/validate these documentation updates? Did you run through the documentation changes to validate the steps? Please list testing steps, if applicable:

These changes were created by the release script.

### Checklist

- [ ] Added the applicable GH Labels
- [ ] Tested/validated documentation
- [ ] My changes follows the documentation standards listed below:
    - [ ] Reviewed the [Planning Guide](https://rstudiopbc.atlassian.net/wiki/spaces/ENG/pages/36343079/Planning+Guide)
    - [ ] Reviewed the [Style Guide](https://rstudiopbc.atlassian.net/wiki/spaces/ENG/pages/36113607/Documentation+Style+Guide) and [Format & Syntax Reference]([https://app.tettra.co/teams/rstudio/pages/format-syntax-reference](https://rstudiopbc.atlassian.net/wiki/spaces/ENG/pages/36408196/Format+Syntax+Reference))
    - [ ] Reviewed the [Doc Workflow](https://rstudiopbc.atlassian.net/wiki/spaces/ENG/pages/36375658/Doc+Workflow)
"""


ADMIN_GUIDE_PR_TEMPLATE="""
Updates for IDE / Workbench release {release}.

:warning: **Before converting from Draft PR:** :warning:

This PR requires manual steps. Before adding reviewers and converting from Draft, make the following updates as needed. If no changes are needed at all, you can simply close this PR.:

- [ ] Update `upgrade.qmd` with any new steps or changes needed for this release. If no special upgrade steps are needed for this release, you can remove the stub that was added by the release script.
- [ ] Verify the release script has correctly updated the `PWB_VERSION` variable in the `launcher-slurm.qmd` file with the new version number.
- [ ] Make any other adhoc changes relevant for this release, such as updates to the Requirements page, installation code snippets etc.
"""


DASH_COM_PR_TEMPLATE="""
Update metadata for IDE / Workbench release {release}.

:warning: **Before converting from Draft PR:** :warning:

This change has been generated by the release script. If any platforms were added/dropped for this release, be sure to manually [update the list of platforms](https://github.com/rstudio/rstudio-com#changing-download-links-and-os-verions) and test your changes.
- [ ] No additional changes were needed :arrow_right: Add reviewers and convert from Draft
- [ ] I made additional changes :arrow_right: Verify changes by [testing locally](https://github.com/rstudio/rstudio-com#testing-changes) before adding reviewers and converting from Draft
"""

AWS_MAIN_PR_TEMPLATE="""
Update metadata for IDE / Workbench release {release}.

This change has been generated by the rstudio/rstudio-pro release script.
"""

LATEST_BUILDS_PR_TEMPLATE="""
Add release for {flower_name} {release}.

This change has been generated by the rstudio/rstudio-pro release script.
"""


def extract_news_content(news_file_contents):
    parts = news_file_contents.split("Release Notes\n\n", 1)
    if len(parts) > 1:
        return parts[1]
    parts = news_file_contents.split("\n\n", 1)
    if len(parts) > 1:
        return parts[1]
    return news_file_contents


# **********************************
# PROCESS STEPS
# **********************************


# SLACK ANNOUNCEMENTS (Not yet in use)


""" def announce_release_publishing_start(
    output_writer, step_num, env_slack_webhook, release, **kw
):
    output_writer.begin(step_num, "Announcing start of release on Slack")
    msg = f":speech_balloon: Starting public release of Connect {release}"
    try:
        slack_notification(env_slack_webhook, msg, channels=SLACK_CHANNELS)
        output_writer.success()
    except Exception as exc:
        output_writer.failure("Slack notification failed", exc)


def announce_release_publishing_complete(
    output_writer, step_num, env_slack_webhook, release, **kw
):
    output_writer.begin(step_num, "Announcing completion of release on Slack")
    msg = f":white_check_mark: Public release of Connect {release} is complete."
    try:
        slack_notification(env_slack_webhook, msg, channels=SLACK_CHANNELS)
        output_writer.success()
    except Exception as exc:
        output_writer.failure("Slack notification failed", exc) """


# JENKINS STABLE-BUILD-DEPLOY


def run_jenkins_build_deploy(
    output_writer, step_num, env_jenkins_username, env_jenkins_token, release, **kw
):
    output_writer.begin(step_num, "Updating current stable version")
    run_jenkins_build(
        output_writer,
        env_jenkins_username,
        env_jenkins_token,
        JENKINS_STABLE_BUILD_DEPLOY_JOB,
        RSTUDIO_VERSION=release,
    )


# RSTUDIO-DASH-COM


def rstudio_dash_com_clone(output_writer, step_num, rstudio_dash_com_repo, **kw):
    clone_repo(output_writer, step_num, rstudio_dash_com_repo)


def get_rstudio_dash_com_branch_name(release):
    short_release = short_version(release)
    return f"workbench-ide-{short_release}-rstudio-dash-com"


def rstudio_dash_com_checkout(
    output_writer, step_num, rstudio_dash_com_repo, release, **kw
):
    checkout_new_branch(
        output_writer,
        step_num,
        rstudio_dash_com_repo,
        get_rstudio_dash_com_branch_name(release),
        get_head_commit(rstudio_dash_com_repo),
    )


def rstudio_dash_com_update_builds(
    output_writer, step_num, rstudio_dash_com_repo, release, **kw
):
    output_writer.begin(step_num, f"Updating {DASH_COM_BUILDS_PATH}")

    try:
        filename = rstudio_dash_com_repo.file_path(DASH_COM_BUILDS_PATH)
        with open(filename, "r") as f:
            contents = f.read()

        data = yaml.safe_load(contents)
        data["rstudio"]["open_source"]["stable"]["desktop"]["ver"] = release
        data["rstudio"]["open_source"]["stable"]["server"]["ver"] = release
        data["rstudio"]["open_source"]["preview"]["ver"] = release
        data["rstudio"]["pro"]["stable"]["desktop"]["ver"] = release
        data["rstudio"]["pro"]["stable"]["server"]["ver"] = release
        data["rstudio"]["pro"]["stable"]["session"]["ver"] = release

        contents = yaml.dump(data, indent=2, default_flow_style=False)
        with open(filename, "w") as f:
            f.write(contents)
        output_writer.success()
    except Exception as exc:
        output_writer.failure("Error updating builds.yaml", exc)


def rstudio_dash_com_commit(
    output_writer, step_num, rstudio_dash_com_repo, release, **kw
):
    commit_branch(
        output_writer, step_num, rstudio_dash_com_repo, DASH_COM_FILES, release
    )


def rstudio_dash_com_push(output_writer, step_num, rstudio_dash_com_repo, **kw):
    push_branch(output_writer, step_num, rstudio_dash_com_repo)


def rstudio_dash_com_open_pr(output_writer, step_num, rstudio_dash_com_repo, release, **kw):
    pr_description = DASH_COM_PR_TEMPLATE.format(release=release)
    open_draft_pr(output_writer, step_num, rstudio_dash_com_repo, release, body=pr_description)


def wait_for_rstudio_dash_com_prs_to_merge(
    output_writer, step_num, rstudio_dash_com_repo, release, **kw,
):
    pr_branches = [
        (rstudio_dash_com_repo, get_rstudio_dash_com_branch_name(release), False),
    ]
    wait_for_pull_requests_to_merge(output_writer, step_num, pr_branches)


# JENKINS DEPLOY-DOWNLOADS


def _run_jenkins_download(output_writer, jenkins_username, jenkins_token, for_real):
    run_jenkins_build(
        output_writer,
        jenkins_username,
        jenkins_token,
        JENKINS_DEPLOY_DOWNLOADS_JOB,
        GIT_SYNC=for_real,
    )


def run_jenkins_download_dryrun(
    output_writer, step_num, env_jenkins_username, env_jenkins_token, **kw
):
    output_writer.begin(step_num, "Deploying downloads page (dry-run)")
    _run_jenkins_download(output_writer, env_jenkins_username, env_jenkins_token, False)


def run_jenkins_download_real(
    output_writer, step_num, env_jenkins_username, env_jenkins_token, **kw
):
    output_writer.begin(step_num, "Deploying downloads page")
    _run_jenkins_download(output_writer, env_jenkins_username, env_jenkins_token, True)


# RELEASE NOTES


def rstudio_clone(output_writer, step_num, rstudio_repo, **kw):
    clone_repo(output_writer, step_num, rstudio_repo)


def rstudio_checkout_release_branch(
    output_writer, step_num, rstudio_repo, release, flower_name, **kw
):
    rel_branch_name = release_branch(flower_name)
    checkout_branch(output_writer, step_num, rstudio_repo, rel_branch_name)


def get_rstudio_branch_name(release):
    short_release = short_version(release)
    return f"workbench-ide-{short_release}-release-notes"


def rstudio_checkout(
    output_writer, step_num, rstudio_repo, release, flower_name, **kw
):
    checkout_new_branch(
        output_writer,
        step_num,
        rstudio_repo,
        get_rstudio_branch_name(release),
        get_head_commit(rstudio_repo)
    )


def rstudio_checkout_hash(
    output_writer, step_num, rstudio_repo, os_tag_commit, **kw
):
    output_writer.begin(step_num, f"Checking out commit {os_tag_commit}")
    rstudio_repo.checkout_branch(os_tag_commit)
    output_writer.success()


def rstudio_pro_checkout_hash(
    output_writer, step_num, rstudio_pro_repo, pro_tag_commit, **kw
):
    output_writer.begin(step_num, f"Checking out commit {pro_tag_commit}")
    rstudio_pro_repo.checkout_branch(pro_tag_commit)
    output_writer.success()


def rstudio_update_release_notes(
    output_writer, step_num, rstudio_repo, release, flower_name, **kw
):
    output_writer.begin(step_num, f"Updating {RSTUDIO_RELEASE_NOTES_PATH}")

    try:
        release_notes = rstudio_repo.file_path(RSTUDIO_RELEASE_NOTES_PATH)
        with open(release_notes, "r") as f:
            release_notes_contents = f.read()

        news_file_path = RSTUDIO_NEWS_FILE_PATH_TEMPLATE.format(
            short_release=short_version(release),
            flower_name=flower_name
        )
        news_file = rstudio_repo.file_path(news_file_path)
        with open(news_file, "r") as f:
            news_file_contents = extract_news_content(f.read())

        to_add = RELEASE_NOTES_TEMPLATE.format(
            short_release=short_version(release),
            flower_name=flower_name_pretty(flower_name),
            release_date=date.today(),
            news=news_file_contents
        )
        marker = '<!-- release-notes-insertion-point: do not remove -->\n'
        release_notes_contents = insert_after(release_notes_contents, marker, to_add)

        with open(release_notes, "w") as f:
            f.write(release_notes_contents)
        output_writer.success()
    except Exception as exc:
        output_writer.failure("Error updating docs/news/index.qmd", exc)


def rstudio_commit(output_writer, step_num, rstudio_repo, release, **kw):
    message_override = f"Update release notes for {release}"
    commit_branch(
        output_writer,
        step_num,
        rstudio_repo,
        RSTUDIO_NEWS_FILES,
        release,
        message_override=message_override
    )


def rstudio_push(output_writer, step_num, rstudio_repo, **kw):
    push_branch(output_writer, step_num, rstudio_repo)


def rstudio_open_pr(
    output_writer, step_num, rstudio_repo, release, flower_name, **kw
):
    title_override = f"Update release notes for {release}"
    rel_branch = release_branch(flower_name)
    pr_description = RSTUDIO_PR_TEMPLATE.format(
        release=release,
        short_release=short_version(release),
        flower_name=flower_name
    )
    open_draft_pr(
        output_writer,
        step_num,
        rstudio_repo,
        release,
        title_override=title_override,
        body=pr_description,
        base=rel_branch
    )


# RSTUDIO-PRO ADMIN GUIDE


def rstudio_pro_clone(output_writer, step_num, rstudio_pro_repo, **kw):
    clone_repo(output_writer, step_num, rstudio_pro_repo)


def rstudio_pro_checkout_release_branch(
    output_writer, step_num, rstudio_pro_repo, release, flower_name, **kw
):
    rel_branch_name = release_branch(flower_name)
    checkout_branch(output_writer, step_num, rstudio_pro_repo, rel_branch_name)


def get_rstudio_pro_admin_guide_branch_name(release):
    short_release = short_version(release)
    return f"workbench-{short_release}-admin-guide-updates"


def rstudio_pro_checkout_admin_guide_branch(
    output_writer, step_num, rstudio_pro_repo, release, **kw
):
    checkout_new_branch(
        output_writer,
        step_num,
        rstudio_pro_repo,
        get_rstudio_pro_admin_guide_branch_name(release),
        get_head_commit(rstudio_pro_repo)
    )


def rstudio_pro_update_admin_guide_update_procedures(
    output_writer, step_num, rstudio_pro_repo, release, flower_name, **kw
):
    output_writer.begin(step_num, f"Updating {ADMIN_GUIDE_UPGRADE_PROCEDURES_PATH}")

    try:
        filename = rstudio_pro_repo.file_path(ADMIN_GUIDE_UPGRADE_PROCEDURES_PATH)
        with open(filename, "r") as f:
            contents = f.read()

        short_release = short_version(release)
        to_add = ADMIN_GUIDE_UPGRADE_PROCEDURES_TEMPLATE.format(
            short_release=short_release
        )
        marker = '<!--# Do not delete this comment: Automatic Release Scripts add upgrade steps here -->'
        contents = insert_before(contents, marker, to_add)

        with open(filename, "w") as f:
            f.write(contents)
        output_writer.success()
    except Exception as exc:
        output_writer.failure(f"Error updating {ADMIN_GUIDE_UPGRADE_PROCEDURES_PATH}", exc)


def rstudio_pro_update_admin_guide_slurm_integration(
    output_writer, step_num, rstudio_pro_repo, release, flower_name, **kw
):
    output_writer.begin(step_num, f"Updating {ADMIN_GUIDE_SLURM_INTEGRATION_PATH}")

    try:
        filename = rstudio_pro_repo.file_path(ADMIN_GUIDE_SLURM_INTEGRATION_PATH)
        with open(filename, "r") as f:
            contents = f.read()

        pwb_version = file_version(release)
        to_add = f"export PWB_VERSION={pwb_version}"
        contents = re.sub(r"export PWB_VERSION=.*", to_add, contents)

        with open(filename, "w") as f:
            f.write(contents)
        output_writer.success()
    except Exception as exc:
        output_writer.failure(f"Error updating {ADMIN_GUIDE_SLURM_INTEGRATION_PATH}", exc)


def rstudio_pro_commit(output_writer, step_num, rstudio_pro_repo, release, **kw):
    message_override = f"Update Admin Guide for {release}"
    commit_branch(
        output_writer,
        step_num,
        rstudio_pro_repo,
        ADMIN_GUIDE_FILES,
        release,
        message_override=message_override
    )


def rstudio_pro_push(output_writer, step_num, rstudio_pro_repo, **kw):
    push_branch(output_writer, step_num, rstudio_pro_repo)


def rstudio_pro_open_admin_guide_pr(
    output_writer, step_num, rstudio_pro_repo, release, flower_name, **kw
):
    title_override = f"Update Admin Guide for {release}"
    rel_branch = release_branch(flower_name)
    pr_description = ADMIN_GUIDE_PR_TEMPLATE.format(release=release)
    open_draft_pr(
        output_writer,
        step_num,
        rstudio_pro_repo,
        release,
        title_override=title_override,
        body=pr_description,
        base=rel_branch
    )


# DOCS.RSTUDIO.COM


def rstudio_docs_clone(output_writer, step_num, rstudio_docs_repo, **kw):
    clone_repo(output_writer, step_num, rstudio_docs_repo)


def get_docs_branch_name(release):
    short_release = short_version(release)
    return f"workbench-ide-{short_release}-docs"


def rstudio_docs_checkout(output_writer, step_num, rstudio_docs_repo, release, **kw):
    checkout_new_branch(
        output_writer,
        step_num,
        rstudio_docs_repo,
        get_docs_branch_name(release),
        get_head_commit(rstudio_docs_repo),
    )


def rstudio_docs_update_vars(
    output_writer, step_num, rstudio_docs_repo, release, **kw
):
    output_writer.begin(step_num, f"Updating {DOCS_VARS_PATH}")

    try:
        filename = rstudio_docs_repo.file_path(DOCS_VARS_PATH)
        with open(filename, "r") as f:
            contents = f.read()

        data = yaml.safe_load(contents)
        data.setdefault("rsp", {})["fileversion"] = file_version(release)
        data.setdefault("rsp", {})["version"] = release
        data.setdefault("rsp", {})["versionNumber"] = short_version(release)

        contents = yaml.dump(data, indent=2, default_flow_style=False)
        with open(filename, "w") as f:
            f.write(contents)
        output_writer.success()
    except Exception as exc:
        output_writer.failure("Error updating server_pro.yml", exc)


def rstudio_docs_update_previous_versions(
    output_writer, step_num, rstudio_docs_repo, release, **kw
):
    output_writer.begin(step_num, f"Updating {DOCS_PREVIOUS_VERSIONS_PATH}")

    try:
        filename = rstudio_docs_repo.file_path(DOCS_PREVIOUS_VERSIONS_PATH)
        with open(filename, "r") as f:
            contents = f.read()

        marker = '<!-- Do not delete this comment: Automation Scripts add release info below here -->\n'
        to_add = PREVIOUS_VERSIONS_TEMPLATE.format(
            short_release=short_version(release),
            release=release,
        )
        contents = insert_after(contents, marker, to_add)

        with open(filename, "w") as f:
            f.write(contents)
        output_writer.success()
    except Exception as exc:
        output_writer.failure("Error updating rstudio.md", exc)


def rstudio_docs_commit(output_writer, step_num, rstudio_docs_repo, release, **kw):
    commit_branch(output_writer, step_num, rstudio_docs_repo, DOCS_FILES, release)


def rstudio_docs_push(output_writer, step_num, rstudio_docs_repo, **kw):
    push_branch(output_writer, step_num, rstudio_docs_repo)


def rstudio_docs_open_pr(output_writer, step_num, rstudio_docs_repo, release, **kw):
    pr_description = DOCS_PR_TEMPLATE.format(release=release)
    open_draft_pr(output_writer, step_num, rstudio_docs_repo, release, body=pr_description)


# PROMOTE DOCS


def wait_for_docs_prs_to_merge(
    output_writer, step_num, release, rstudio_repo, rstudio_pro_repo, rstudio_docs_repo, **kw
):
    pr_branches = [
        (rstudio_repo, get_rstudio_branch_name(release), True),
        (rstudio_docs_repo, get_docs_branch_name(release), True),
        (rstudio_pro_repo, get_rstudio_pro_admin_guide_branch_name(release), False),
    ]
    wait_for_pull_requests_to_merge(output_writer, step_num, pr_branches)


def run_jenkins_promote_docs(
    output_writer, step_num, env_jenkins_username, env_jenkins_token, release, flower_name, **kw
):
    output_writer.begin(step_num, "Promoting docs")
    jenkins_job = JENKINS_PROMOTE_DOCS_JOB_TEMPLATE.format(
        release_branch=release_branch(flower_name)
    )
    run_jenkins_build(
        output_writer,
        env_jenkins_username,
        env_jenkins_token,
        jenkins_job,
        RSTUDIO_VERSION=short_version(release),
        PUBLISH=True,
        RELEASE=True,
    )


# RSTUDIO AWS-MAIN


def rstudio_aws_main_clone(output_writer, step_num, rstudio_aws_main_repo, **kw):
    clone_repo(output_writer, step_num, rstudio_aws_main_repo)


def get_rstudio_aws_main_branch_name(release):
    short_release = short_version(release)
    return f"workbench-ide-{short_release}-rstudio-aws-main"


def rstudio_aws_main_checkout(
    output_writer, step_num, rstudio_aws_main_repo, release, **kw
):
    checkout_new_branch(
        output_writer,
        step_num,
        rstudio_aws_main_repo,
        get_rstudio_aws_main_branch_name(release),
        get_head_commit(rstudio_aws_main_repo),
    )


def rstudio_aws_main_update_redirects(
    output_writer, step_num, rstudio_aws_main_repo, release, **kw
):
    output_writer.begin(step_num, f"Updating {AWS_MAIN_REDIRECTS_PATH}")

    try:
        redirects = rstudio_aws_main_repo.file_path(AWS_MAIN_REDIRECTS_PATH)
        with open(redirects, "r") as f:
            redirects_contents = f.read()
        to_add = AWS_MAIN_TEMPLATE.format(
            short_release=short_version(release),
            build_number=version_build_number(release),
            pro_number=version_pro_number(release),
        )
        marker = '[\n'
        contents = insert_after(redirects_contents, marker, to_add)

        with open(redirects, "w") as f:
            f.write(contents)
        output_writer.success()
    except Exception as exc:
        output_writer.failure("Error updating download2 redirects json", exc)


def rstudio_aws_main_commit(
    output_writer, step_num, rstudio_aws_main_repo, release, **kw
):
    commit_branch(
        output_writer, step_num, rstudio_aws_main_repo, AWS_MAIN_FILES, release
    )


def rstudio_aws_main_push(output_writer, step_num, rstudio_aws_main_repo, **kw):
    push_branch(output_writer, step_num, rstudio_aws_main_repo)


def rstudio_aws_main_open_pr(output_writer, step_num, rstudio_aws_main_repo, release, **kw):
    pr_description = AWS_MAIN_PR_TEMPLATE.format(release=release)
    open_draft_pr(output_writer, step_num, rstudio_aws_main_repo, release, body=pr_description)


# LATEST BUILDS (dailies.rstudio.com)


def rstudio_latest_builds_clone(output_writer, step_num, rstudio_latest_builds_repo, **kw):
    clone_repo(output_writer, step_num, rstudio_latest_builds_repo)


def get_rstudio_latest_builds_branch_name(release):
    return f"{release}-release"


def rstudio_latest_builds_checkout(
    output_writer, step_num, rstudio_latest_builds_repo, release, **kw
):
    checkout_new_branch(
        output_writer,
        step_num,
        rstudio_latest_builds_repo,
        get_rstudio_latest_builds_branch_name(release),
        get_head_commit(rstudio_latest_builds_repo),
    )


def rstudio_latest_builds_create_release_file(
    output_writer, step_num, rstudio_latest_builds_repo, flower_name, release, **kw
):
    output_writer.begin(step_num, f"Adding {flower_name} release to {rstudio_latest_builds_repo}")

    try:
        release_filename = RSTUDIO_LATEST_BUILDS_RELEASE_PATH_TEMPLATE.format(
            flower_name=flower_name,
            release=release
        )
        release_contents = LATEST_BUILDS_RELEASE_FILE_TEMPLATE.format(
            release=release,
            short_release=short_version(release),
            release_date=date.today().isoformat() + "T00:00:00+0000"
        )

        release_filename = rstudio_latest_builds_repo.file_path("") + release_filename
        os.makedirs(os.path.dirname(release_filename), exist_ok=True)
        with open(release_filename, "w") as f:
            f.write(release_contents)

        output_writer.success()
    except Exception as exc:
        output_writer.failure(f"Error creating release in {rstudio_latest_builds_repo}:", exc)


def rstudio_latest_builds_commit(
    output_writer, step_num, rstudio_latest_builds_repo, flower_name, release, **kw
):
    release_filename = RSTUDIO_LATEST_BUILDS_RELEASE_PATH_TEMPLATE.format(
            flower_name=flower_name,
            release=release
        )
    commit_branch(
        output_writer, step_num, rstudio_latest_builds_repo, release_filename, release, message_override=f"Add {flower_name} {release} release"
    )


def rstudio_latest_builds_push(output_writer, step_num, rstudio_latest_builds_repo, **kw):
    push_branch(output_writer, step_num, rstudio_latest_builds_repo)


def rstudio_latest_builds_open_pr(output_writer, step_num, rstudio_latest_builds_repo, flower_name, release, **kw):
    pr_description = LATEST_BUILDS_PR_TEMPLATE.format(
        flower_name=flower_name, release=release
        )
    open_draft_pr(output_writer, step_num, rstudio_latest_builds_repo, release, body=pr_description)


def wait_for_update_links_prs_to_merge(
    output_writer, step_num, release, rstudio_aws_main_repo, rstudio_latest_builds_repo, **kw
):
    pr_branches = [
        (rstudio_aws_main_repo, get_rstudio_aws_main_branch_name(release), True),
        (rstudio_latest_builds_repo, get_rstudio_latest_builds_branch_name(release), True),
    ]
    wait_for_pull_requests_to_merge(output_writer, step_num, pr_branches)


# PR MERGE


def wait_for_pull_requests_to_merge(output_writer, step_num,pr_branches, **kw):
    """
    Waits for the specified pull requests to merge.

    This function continuously checks the status of the provided pull requests
    and waits until all of them are either merged or closed. If a pull request
    is flagged as merge required, but is closed without being merged, it logs
    a failure message.

    Args:
        pr_branches (list): A list of tuples, where each tuple contains:
            - repo (Repository): The repository object.
            - branch (str): The branch name associated with the pull request.
            - requires_merged_at (bool): A flag indicating if the pull request must be merged.

    Raises:
        Exception: If a pull request is closed without being merged when it is required to be merged.
        """
    output_writer.begin(step_num, f"Waiting for you to merge the {len(pr_branches)} PRs")
    while pr_branches != []:
        for repo, branch, requires_merged_at in pr_branches:
            pr = repo.get_pull_request_for_branch(branch)
            if pr is None:
                output_writer.failure(
                    f"Couldn't get PR for branch {branch} in {repo.repo}"
                )
            url = pr["html_url"]
            if pr["state"] == "closed":
                if pr.get("merged_at") is None and requires_merged_at is not False:
                    output_writer.failure(
                        f"Pull request was closed without merging: {url}"
                    )
                output_writer.busy_feedback("✅")
                pr_branches.remove((repo, branch, requires_merged_at))
            else:
                time.sleep(CI_POLL_INTERVAL)
    output_writer.success()


# OS - PRO SYNC


def wait_for_os_pro_sync(
    output_writer, step_num, rstudio_repo, rstudio_pro_repo, release, flower_name, **kw,
):
    release_notes_branch_name = get_rstudio_branch_name(release)
    checkout_branch(output_writer, step_num, rstudio_repo, release_notes_branch_name)

    # the last commit we made on the OS release notes branch was to update the release notes
    # this is the commit we want to see on the main branch of Pro before continuing
    ref = rstudio_repo.get_commit("HEAD")

    output_writer.begin(step_num, f"Waiting for you to sync OS and Pro at {ref}")
    found = rstudio_pro_repo.get_commit_for_repo(ref)

    while found is None:
        time.sleep(CI_POLL_INTERVAL)
        found = rstudio_pro_repo.get_commit_for_repo(ref)

    output_writer.busy_feedback("✅")
    output_writer.success()


# RELEASE TAGGING


def rstudio_check_tag_commit(output_writer, step_num, rstudio_repo, tagname, os_tag_commit, release, **kw):
    os_tagname = os_tag_name(tagname)
    output_writer.begin(step_num, f"Checking {rstudio_repo} for commit to tag with {os_tagname}")
    if os_tag_commit is None:
        output_writer.failure(step_num, f"Unable to tag Open Source release {os_tagname}, because no --os_tag_commit was provided. You can get the Open Source commit hash by visiting https://dailies.rstudio.com/version/{release}/ and clicking on the Details link of an Open Source binary.")

    output_writer.success()


def rstudio_verify_tag_commit(output_writer, step_num, rstudio_repo, tagname, os_tag_commit, **kw):
    os_tagname = os_tag_name(tagname)
    output_writer.begin(step_num, f"Verifying {os_tagname} matches commit {os_tag_commit} in {rstudio_repo}")
    repoVersion = release_version_from_repo(rstudio_repo).strip()
    if f'v{repoVersion}' != os_tagname:
        output_writer.failure(step_num, f"Tag {os_tagname} does not match the version calculated by rstudio-version.sh (v{repoVersion}) in {rstudio_repo} for commit {os_tag_commit}. Verify you provided the correct commit hash for {rstudio_repo}. You can manually verify the version by running: `cd {rstudio_repo.file_path('')} && git checkout {os_tag_commit} && ./docker/jenkins/rstudio-version.sh`")

    output_writer.success()


def rstudio_tag(output_writer, step_num, rstudio_repo, tagname, **kw):
    os_tagname = os_tag_name(tagname)
    output_writer.begin(step_num, f"Tagging Open Source release {os_tagname}")
    rstudio_repo.create_tag(os_tagname)
    output_writer.success()


def rstudio_push_tag(output_writer, step_num, rstudio_repo, tagname, **kw):
    output_writer.begin(step_num, "Pushing the Open Source tag to github")
    rstudio_repo.push_tags()
    os_tagname = os_tag_name(tagname)
    tag_url = github_html_url(rstudio_repo.repo, "releases/tag", os_tagname)
    output_writer.success(f"Tag {os_tagname}: {tag_url}")


def rstudio_pro_check_tag_commit(output_writer, step_num, rstudio_pro_repo, tagname, pro_tag_commit, release, **kw):
    output_writer.begin(step_num, f"Checking {rstudio_pro_repo} for commit to tag with {tagname}")
    if pro_tag_commit is None:
        output_writer.failure(step_num, f"Unable to tag Pro release {tagname}, because no --pro_tag_commit was provided. You can get the Pro commit hash by visiting https://dailies.rstudio.com/version/{release}/ and clicking on the Details link of a Pro binary.")

    output_writer.success()


def rstudio_pro_verify_tag_commit(output_writer, step_num, rstudio_pro_repo, tagname, pro_tag_commit, **kw):
    output_writer.begin(step_num, f"Verifying {tagname} matches commit {pro_tag_commit} in {rstudio_pro_repo}")
    repoVersion = release_version_from_repo(rstudio_pro_repo).strip()
    if f'v{repoVersion}' != tagname:
        output_writer.failure(step_num, f"Tag {tagname} does not match the version calculated by rstudio-version.sh (v{repoVersion}) in {rstudio_pro_repo} for commit {pro_tag_commit}. Verify you provided the correct commit hash for {rstudio_pro_repo}. You can manually verify the version by running: `cd {rstudio_pro_repo.file_path('')} && git checkout {pro_tag_commit} && ./docker/jenkins/rstudio-version.sh`")

    output_writer.success()


def rstudio_pro_tag(output_writer, step_num, rstudio_pro_repo, tagname, **kw):
    output_writer.begin(step_num, f"Tagging Pro release {tagname}")
    rstudio_pro_repo.create_tag(tagname)
    output_writer.success()


def rstudio_pro_push_tags(output_writer, step_num, rstudio_pro_repo, tagname, **kw):
    output_writer.begin(step_num, "Pushing the Pro tag to github")
    rstudio_pro_repo.push_tags()
    tag_url = github_html_url(rstudio_pro_repo.repo, "releases/tag", tagname)
    output_writer.success(f"Tag {tagname}: {tag_url}")


""" def verify_docs_installation_page(output_writer, step_num, release, **kw):
    output_writer.begin(step_num, "Waiting for docs installation page to update")
    expected = f"rsc-installer.sh {release}"

    retries = 100
    interval = 15

    while retries > 0:
        content = requests.get(DOCS_INSTALLATION_URL).text
        if expected in content:
            output_writer.success(DOCS_INSTALLATION_URL)
            return

        output_writer.busy_feedback()
        retries -= 1
        time.sleep(interval)

    output_writer.failure(f"Could not find '{expected}' in {DOCS_INSTALLATION_URL}") """


# ESCROW


def _run_escrow(output_writer, env_jenkins_username, env_jenkins_token, tagname, dry_run):
    """
    Executes the Jenkins escrow job workflow on the given tag name
    :param tagname: github tag to escrow (e.g. `v2024.04.0+735.pro3`)
    :type tagname: str
    :param dry_run: if true, executes escrow as a dry run.
    :type dry_run: bool
    """
    run_jenkins_build(
        output_writer,
        env_jenkins_username,
        env_jenkins_token,
        JENKINS_EXCROW_PRO_JOB,
        releaseTag=tagname,
        dryRun=dry_run,
    )


def escrow_source_code_dryrun(output_writer, step_num, env_jenkins_username, env_jenkins_token, tagname, **kw):
    output_writer.begin(step_num, "Escrowing source code (dry-run)")
    _run_escrow(output_writer, env_jenkins_username, env_jenkins_token, tagname, True)


def escrow_source_code(output_writer, step_num, env_jenkins_username, env_jenkins_token, tagname, **kw):
    output_writer.begin(step_num, "Escrowing source code")
    _run_escrow(output_writer, env_jenkins_username, env_jenkins_token, tagname, False)


# **********************************
# ASSEMBLE STEPS FOR PUBLISHING
# **********************************


#PUBLISHING_START_STEPS = [announce_release_publishing_start]

## STAGE 1: Update the stable version and deploy downloads

PROMOTE_STABLE_VERSION_STEPS = [
    # Trigger the stable-build-deploy Jenkins pipeline, which will update
    # the current.ver buckets and copy the binaries to the s3 release buckets
    run_jenkins_build_deploy,
]

RSTUDIO_DASH_COM_STEPS = [
    # Update IDE version in the rstudio/rstudio-com repository (this is used
    # to generate the downloads.json and propagates to the public site)
    rstudio_dash_com_clone,
    rstudio_dash_com_checkout,
    rstudio_dash_com_update_builds,
    rstudio_dash_com_commit,
    rstudio_dash_com_push,
    rstudio_dash_com_open_pr,
]

RSTUDIO_DASH_COM_MERGE_STEPS = [
    # Don't run deploy-downloads job until the PRs are merged
    wait_for_rstudio_dash_com_prs_to_merge
]

DEPLOY_DOWNLOADS_STEPS = [
    # Trigger the Jenkins jobs to rebuild downloads.json
    run_jenkins_download_dryrun,
    run_jenkins_download_real,
]

## STAGE 2: Now that links are live (or should be soon), update release notes and docs

RSTUDIO_RELEASE_NOTES_STEPS = [
    # Update release notes on release branch
    rstudio_clone,
    rstudio_checkout_release_branch,
    rstudio_checkout,
    rstudio_update_release_notes,
    rstudio_commit,
    rstudio_push,
    rstudio_open_pr
]

RSTUDIO_DOCS_STEPS = [
    # Bump docs version, update Previous Versions page
    rstudio_docs_clone,
    rstudio_docs_checkout,
    rstudio_docs_update_vars,
    rstudio_docs_update_previous_versions,
    rstudio_docs_commit,
    rstudio_docs_push,
    rstudio_docs_open_pr,
]

RSTUDIO_ADMIN_GUIDE_STEPS = [
    # Update upgrade procedures page in Admin Guide
    rstudio_pro_clone,
    rstudio_pro_checkout_release_branch,
    rstudio_pro_checkout_admin_guide_branch,
    rstudio_pro_update_admin_guide_update_procedures,
    rstudio_pro_update_admin_guide_slurm_integration,
    rstudio_pro_commit,
    rstudio_pro_push,
    rstudio_pro_open_admin_guide_pr
]

DOCS_MERGE_STEPS = [
    # Don't run the Docs pipeline until the PRs are merged
    wait_for_docs_prs_to_merge
]

PROMOTE_DOCS_STEP = [
    # Trigger the Jenkins job to promote the docs
    run_jenkins_promote_docs
]

## STAGE 3: Update AWS redirects and add release to the dailies site

RSTUDIO_AWS_MAIN_STEPS = [
    # Add release version to rstudio/aws-main repository to redirect requests to
    # the short release download URL to the correct location.
    rstudio_aws_main_clone,
    rstudio_aws_main_checkout,
    rstudio_aws_main_update_redirects,
    rstudio_aws_main_commit,
    rstudio_aws_main_push,
    rstudio_aws_main_open_pr,
]

RSTUDIO_LATEST_BUILDS_STEPS = [
    # Add release to rstudio/latest-builds repository to display this release
    # on the release page on dailies.rstudio.com
    rstudio_latest_builds_clone,
    rstudio_latest_builds_checkout,
    rstudio_latest_builds_create_release_file,
    rstudio_latest_builds_commit,
    rstudio_latest_builds_push,
    rstudio_latest_builds_open_pr,
]

UPDATE_LINKS_MERGE_STEPS = [
    # the release isn't complete until the PRs are merged
    wait_for_update_links_prs_to_merge
]

## STAGE 4: Tag and escrow

OS_RELEASE_TAG_STEPS = [
    # Tag the release in the Open Source repo
    rstudio_check_tag_commit,
    rstudio_checkout_hash,
    rstudio_verify_tag_commit,
    rstudio_tag,
    rstudio_push_tag,
    rstudio_checkout_release_branch
]

PRO_RELEASE_TAG_STEPS = [
    # Tag the release in the Pro repo
    rstudio_pro_check_tag_commit,
    rstudio_pro_checkout_hash,
    rstudio_pro_verify_tag_commit,
    rstudio_pro_tag,
    rstudio_pro_push_tags,
    rstudio_pro_checkout_release_branch
]

ESCROW_STEPS = [
    # Escrow source code
    escrow_source_code_dryrun,
    escrow_source_code,
]

#DOCS_VERIFY_STEPS = [
    # Verify install instructions on docs.posit.co
#    verify_docs_installation_page,
#]

# don't deploy news until Pro is UTD with OS
#OS_PRO_SYNC_STEPS = [wait_for_os_pro_sync]

#RSTUDIO_NEWS_PIPELINE_STEPS = [
    #TODO: Once Release Notes PR is merged into open source
    #  1. Pull OS release branch into OS main
    #       - checkout rstudio main
    #       - git pull origin rel-cherry-blossom
    #       - git push
    #  2. Sync OS release branch and Pro release branch
    #       - checkout rstudio-pro release branch
    #       - somehow execute "pull-upstream.sh rel-cherry-blossom"
    #  3. Sync OS main and Pro main
    #       - checkout rstudio-pro main
    #       - somehow execute "pull-upstream.sh"
    #  4. Run Jenkins news-pipeline
    #
    # Instead... get hash of last commit on OS release branch (the last commit we made was
    # for the release notes) detect once that commit is found on Pro main branch, and then proceed?
#]

UPDATE_DOCS_STEPS = RSTUDIO_RELEASE_NOTES_STEPS + RSTUDIO_DOCS_STEPS + RSTUDIO_ADMIN_GUIDE_STEPS
UPDATE_LINKS_STEPS = RSTUDIO_AWS_MAIN_STEPS + RSTUDIO_LATEST_BUILDS_STEPS
RSTUDIO_RELEASE_TAG_STEPS = OS_RELEASE_TAG_STEPS + PRO_RELEASE_TAG_STEPS

STEPS = (
    #PUBLISHING_START_STEPS
    PROMOTE_STABLE_VERSION_STEPS
    + RSTUDIO_DASH_COM_STEPS
    + RSTUDIO_DASH_COM_MERGE_STEPS
    + DEPLOY_DOWNLOADS_STEPS
    + UPDATE_DOCS_STEPS
    + UPDATE_LINKS_STEPS
    + RSTUDIO_RELEASE_TAG_STEPS
    + ESCROW_STEPS
    + DOCS_MERGE_STEPS
    + PROMOTE_DOCS_STEP
    + UPDATE_LINKS_MERGE_STEPS
    #+ OS_PRO_SYNC_STEPS
    #+ RSTUDIO_NEWS_PIPELINE_STEPS
    #+ DOCS_VERIFY_STEPS
    #+ PUBLISHING_COMPLETE_STEPS
)

PROGRAM_HELP = """
Use this script to publish a Workbench/IDE release for external customer use.

Before Running
--------------
* Identify the release number to publish.
* Create the file scripts/release/release.env defining these variables:

GITHUB_TOKEN=<a GitHub personal access token that you have created>
JENKINS_USERNAME=<your Jenkins username, typically your email address>
JENKINS_TOKEN=<a Jenkins API token that you have created>

While Running
-------------
The script will perform commits and pushes. If you have
a hardware security key that requires authorization, you may need to
provide it several times.

Errors
------
If a step fails, you can resume at that point to retry the failed step.
Step numbers are included in the output; specify the failed step number
using the --step argument.

Do not attempt to re-run steps that have succeeded.
"""


def parse_args():
    parser = argparse.ArgumentParser(
        description="Publish a Workbench/IDE release.",
        epilog=PROGRAM_HELP,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    parser.add_argument(
        "release",
        type=release_number,
        help='Release number. Must be of the form "YYYY.MM.PATCH+<OS_BUILD_NUMBER>.<PRO_BUILD_NUMBER>".',
    )
    parser.add_argument(
        "flower_name",
        type=str,
        help='Required. Release flower name, lower case and hyphenated, ex.) "cherry-blossom".'
    )
    parser.add_argument(
        "--step",
        type=int,
        choices=range(0, len(STEPS)),
        default=0,
        help="Resume at the specified step.",
        metavar="STEP",
    )
    parser.add_argument(
        "--os_tag_commit",
        type=str,
        help="The Open Source commit to tag with the release version"
    )
    parser.add_argument(
        "--pro_tag_commit",
        type=str,
        help="The Pro commit to tag with the release version"
    )
    args = parser.parse_args()
    args.tagname = "v" + args.release
    args.message = f"Bump IDE to version {args.release}"

    args.rstudio_repo = RSTUDIO_REPO
    args.rstudio_pro_repo = RSTUDIO_PRO_REPO
    args.rstudio_docs_repo = RSTUDIO_DOCS_REPO
    args.rstudio_dash_com_repo = RSTUDIO_DASH_COM_REPO
    args.rstudio_aws_main_repo = RSTUDIO_AWS_MAIN_REPO
    args.rstudio_latest_builds_repo = RSTUDIO_LATEST_BUILDS_REPO

    args.env_github_token = read_env_github_token()
    args.env_jenkins_username = read_env_jenkins_username()
    args.env_jenkins_token = read_env_jenkins_token()
    #args.env_slack_webhook = read_env_slack_webhook()

    return args


def run_publish(steps, args):
    print(f"Starting release publishing for {args.release}")

    output_writer = OutputWriter()

    # Iterate over the requested steps, keeping step numbers
    # consistent across runs.
    for i in range(args.step, len(steps)):
        # Pass the command line arguments as keyword args
        # to simplify accessing them in each step function.
        # Include `args` itself so steps can modify if needed.
        steps[i](output_writer, i, **(args.__dict__), args=args)

    print(f"Finished publishing release {args.release}")


if __name__ == "__main__":
    args = parse_args()
    run_publish(STEPS, args)
