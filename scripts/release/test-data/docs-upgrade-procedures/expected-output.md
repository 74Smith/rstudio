---
title: Upgrading Posit Workbench
description: Instructions for how to upgrade Workbench.
---

# Upgrade Posit Workbench {: #upgrade-rstudio-workbench}

--8<-- "rsw/upgrade/snippets/support-warning.md"

## Overview 

These instructions describe the configuration requirements and how to upgrade Posit Workbench, *formerly RStudio Workbench and RStudio Server Pro[^1]*.

[^1]: {% include 'macros/rstudio-refs.md' %}

--8<-- "common-snippets/eula-pro-products.md"

## Requirements

- Your environment must be running *RStudio Server Pro or RStudio Workbench version 1.4, or greater* (including versions of Posit Workbench)


## Upgrade

Before you begin:

- These upgrade procedures are not incremental. 
    - Therefore, if you wish to upgrade to versions 2022.02.0+, then you *do not* need to complete the section to Upgrading to 2021.09.0+.
- We recommend that you upgrade to the latest version of Workbench. Please review the [Release Notes](https://www.rstudio.com/products/rstudio/release-notes/) prior to performing an upgrade.

??? info "If you want to upgrade from Open Source to Workbench"

    For Open Source to Workbench:

    - If you currently have RStudio Server Open Source installed and want to upgrade to Workbench, then please follow the procedures available in the [Upgrading from Open Source to Workbench](https://support.rstudio.com/hc/en-us/articles/216079967-Upgrading-RStudio-Workbench-or-RStudio-Server) section of the support article.

### Upgrade Behavior

If you upgrade of Workbench and an existing version of the server is currently running, then the upgrade process will also ensure that active sessions are immediately migrated to the new version.

This includes the following behavior:

- Running R sessions are suspended so that future interactions with the server automatically launch the updated R session binary.
-  Connected browser clients are notified that a new version is available and automatically refreshes themselves.
- The core server binary restarts.


### Upgrading to Version 2023.03.0+

There are no additional requirements to upgrade to version 2023.03.0+. Continue to the [Upgrade Procedures](#upgrade-procedures) section below.

### Upgrading to Version 9999.99.9+

There are no additional requirements to upgrade to version 9999.99.9+. Continue to the [Upgrade Procedures](#upgrade-procedures) section below.

## Upgrade Procedures

--8<-- "rsw/upgrade/snippets/support-warning.md"

!!! important
    Review the applicable Upgrade - Administrative Requirements sections (above) for the desired version that you wish to upgrade to prior to continuing with this section.

    There are additional configuration requirements that must be satisfied for a successful upgrade. Failure to do so may result in an unsuccessful upgrade with configuration issues.


1. Notify users ahead of time of the upgrade. You can use the [admin notification feature](https://docs.posit.co/ide/server-pro/rstudio_pro_sessions/notifications.html).
1. Check if there are any active sessions running: `sudo rstudio-server active-sessions`
    1. If there are active sessions, then [suspend all](https://docs.posit.co/ide/server-pro/server_management/core_administrative_tasks.html#managing-active-sessions) active user sessions: `sudo rstudio-server suspend-all`.
2. Put the old version of the server into [offline mode](https://docs.posit.co/ide/server-pro/server_management/core_administrative_tasks.html#taking-the-workbench-server-offline): `sudo rstudio-server offline`.
3. Download and upgrade Workbench:


=== "RHEL 8"
    ```
    $ curl -O https://download2.rstudio.org/server/rhel8/x86_64/rstudio-workbench-rhel-{{ vars.server_pro.rsp.fileversion }}-x86_64.rpm
    $ sudo yum install rstudio-workbench-rhel-{{ vars.server_pro.rsp.fileversion }}-x86_64.rpm
    ```

=== "RHEL/CentOS 7 / Amazon Linux 2"
    ```
    $ curl -O https://download2.rstudio.org/server/centos7/x86_64/rstudio-workbench-rhel-{{ vars.server_pro.rsp.fileversion }}-x86_64.rpm
    $ sudo yum install rstudio-workbench-rhel-{{ vars.server_pro.rsp.fileversion }}-x86_64.rpm
    ```

=== "Ubuntu 18/20 / Debian 10"
    ```
    $ sudo apt-get install gdebi-core
    $ curl -O https://download2.rstudio.org/server/bionic/amd64/rstudio-workbench-{{ vars.server_pro.rsp.fileversion }}-amd64.deb
    $ sudo gdebi rstudio-workbench-{{ vars.server_pro.rsp.fileversion }}-amd64.deb
    ```

=== "Ubuntu 22"
    ```
    $ sudo apt-get install gdebi-core
    $ curl -O https://download2.rstudio.org/server/jammy/amd64/rstudio-workbench-{{ vars.server_pro.rsp.fileversion }}-amd64.deb
    $ sudo gdebi rstudio-workbench-{{ vars.server_pro.rsp.fileversion }}-amd64.deb
    ```

=== "SUSE 15 SP3 / openSUSE 15.3"
    ```
    $ curl -O https://download2.rstudio.org/server/opensuse15/x86_64/rstudio-workbench-{{ vars.server_pro.rsp.fileversion }}-x86_64.rpm
    $ sudo zypper install rstudio-workbench-{{ vars.server_pro.rsp.fileversion }}-x86_64.rpm
    ```

!!! info ""
    For older versions of RStudio, please review the [Previous Versions](../../previous-versions/index.md) page.

<ol start="5">
<li>Restart the server: <code>sudo rstudio-server restart</code>.</li>
<li>Put the new version <a href="https://docs.rstudio.com/ide/server-pro/server-management.html#taking-the-server-offline">online</a>: <code>sudo rstudio-server online</code>.</li>
</ol>

!!! info ""
    The service will never be truly down (in the sense that users see a failure to connect). The offline mode keeps users from trying to start new sessions while you’re doing the upgrade.

Your configuration and settings remain unchanged from the previous version, and if you are running Workbench, your license status will remain untouched as well.


## Additional information

For more information about upgrading RStudio Workbench, navigate to section [2.1.6 Upgrading to a New
Version](https://docs.rstudio.com/ide/server-pro/server_management/core_administrative_tasks.html#upgrading-to-a-new-version)
of the Admin Guide.

For addition information about Upgrading to a later version of RStudio Server, please reference this
[Support Article](https://support.rstudio.com/hc/en-us/articles/216079967-Upgrading-RStudio-Server#:~:text=Install%20the%20new%20version%20of,online%3A%20sudo%20rstudio%2Dserver%20online).
