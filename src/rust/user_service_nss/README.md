# User Service NSS Library

This directory contains [an NSS module](https://www.gnu.org/software/libc/manual/html_node/Name-Service-Switch.html) that surfaces users from a Posit Workbench instance to a local Linux system by querying its [SCIM API](https://en.wikipedia.org/wiki/System_for_Cross-domain_Identity_Management). The module provides functionality for the following NSS databases:

* `passwd`
* `group`
* `shadow`

To see the a full description of how this module works with the user provisioning service, check out the [spec on Confluence](https://positpbc.atlassian.net/wiki/spaces/IDEWB/pages/62291969/Spec+Native+User+Provisioning+for+Workbench).

## Building

This library is built using the [Rust](https://www.rust-lang.org/) programming language. To build this library, you will need to install the Rust toolchain. The dependencies scripts in this repository will install the Rust toolchain for you, but a few environment variables must be set in order to use the rust toolchain, as the dependencies script will install Rust to:

```
${RSTUDIO_TOOLS_HOME}/common/overlay/rust
```

For local development, this will usually be:

```
${RSTUDIO_PRO_REPO}/dependencies/common/overlay/rust
```

On our docker build images, this location will be:

```
/opt/rstudio-tools/dependencies/common/overlay/rust
```

To use the Rust toolchain, you will need to set the following environment variables:

```
export PATH=${RSTUDIO_TOOLS_HOME}/common/overlay/rust/bin:${PATH}
export CARGO_HOME=${RSTUDIO_TOOLS_HOME}/common/overlay/rust
export RUSTUP_HOME=${RSTUDIO_TOOLS_HOME}/common/overlay/rust
```

## Installation

This library is integrated with CMAKE's install system and should install all of the necessary components when running the CMAKE install command. The library itself will be installed to `/bin` directory of the Posit Workbench install location, but a symlink will also be installed at the system library location determined by CMAKE's `GNUInstallDirs`. On debian systems, this is usually something similar to `/usr/lib/x86_64-linux-gnu`.

## Configuration

The CMAKE install steps will also modify the NSS configuration file at `/etc/nsswitch.conf` to include the Posit Workbench User Service NSS module. The NSS module will be added to the following databases:

* `passwd`
* `group`
* `shadow`

The NSS module will be added to the end of the list of modules for each database, so it will be the last module to be queried for each database.

## Manual Installation Steps

For customers that use the session component packages instead of the full Posit Workbench install, the following steps can be used to manually install the User Service NSS module:

1. Make a symlink from `/usr/lib/rstudio-server/bin` to a system library location, such as `/usr/lib/x86_64-linux-gnu` on debian systems or `/usr/lib64` on RHEL systems. E.g.: 

   `sudo ln -sf /usr/lib/rstudio-server/bin/libnss_pwb.so /usr/lib/x86_64-linux-gnu/libnss_pwb.so.2`

   `sudo ln -sf /usr/lib/rstudio-server/bin/libnss_pwb.so /usr/lib64/libnss_pwb.so.2`

2. Configure pwb as a nss database:
   
   a. On debian based systems, add `pwb` to the end of the `passwd`, `group`, and `shadow` lines in `/etc/nsswitch.conf`. E.g.:

```ini
passwd:         files systemd pwb
group:          files systemd pwb
shadow:         files pwb
gshadow:        files

hosts:          files mdns4_minimal [NOTFOUND=return] dns
networks:       files

protocols:      db files
services:       db files
ethers:         db files
rpc:            db files

netgroup:       nis
```
  b. On RHEL based systems, follow the instructions in the admin guide for configuring the `libnss_pwb` module.

3. Follow the instructions in the admin guide for configuring the `libnss_pwb` module (set the Workbench host and the admin and user API tokens).
