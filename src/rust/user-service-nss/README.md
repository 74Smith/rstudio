# User Service NSS Library

This Rust library provides a NSS module that surfaces users provisioned to the Posit Workbench User Service to to the local system. This library provides functionality for the following NSS databases:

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