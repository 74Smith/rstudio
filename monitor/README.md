
# RStudio Monitor Package Build

## Purpose

This folder contains build scripts which produce the *Monitor Package*, which is an assortment of binaries that are compiled from sources in RStudio Workbench and packaged for consumption in other RStudio professional products, including Shiny Server Pro, Posit Package Manager, and Posit Connect.

These binaries include:

- Resource monitoring utilities (the reason for original name of the package)
- PAM session utilities
- The `rsandbox` executable for running R code in a container-like sandbox
- License management utilities based on LimeLM

## Builds

Because the monitor package includes license management utilities that are seeded with product GUIDs, it must be rebuilt for each individual product, and because it's built on Linux, it also needs flavors for different Linux operating systems. The exact set of products and operating systems fluctuates, of course.

The build script is in `package/linux` rather than in this folder. You can find it here:

https://github.com/rstudio/rstudio-pro/blob/main/package/linux/make-monitor-package

The `Jenkinsfile.monitor` file in the `jenkins` folder is also useful when working out how builds of the Monitor Package happen in the lab.

## Building Locally

To test changes or produce a Monitor Package locally (without configuring your machine), use the `docker-compile-monitor.sh` script, which will create a Docker container (using the same `Dockerfile` used in the build lab) and then build the Monitor Package inside the container.

The command takes (1) an Linux flavor, (2) the product for which to build binaries, and (3) the version to give the resultant package. For example, to produce the Monitor Package for Posit Connect and give it the version 2021-07.0.200:

```bash
export CONTAINER_ARCH=amd64
./docker-compile-monitor.sh jammy connect 2023-11.0.100

# After an initial build, you can iterate with:
REBUILD=t ./docker-compile-monitor.sh jammy connect 2023-11.0.100
```

## Testing locally

If you are testing the license-manager, you'll need the `license-manager.conf`
file associated with your product and a `license-manager` script that sets
`LD_LIBRARY_PATH`.

```bash
# build results mounted into the container and available at: 
#     /package/linux/build-Monitor-connect-jammy/rsp-monitor-connect-amd64-2023-11.0.100/
docker run -it --rm -v "$(pwd)/../package:/package" -w /package ubuntu:jammy
```
