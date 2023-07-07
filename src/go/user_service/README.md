# Workbench User Service

## Prerequisites

### Go Toolchain

The go dependencies should already be installed with the main dependencies here: `dependencies/common/overlay/go/`

If not, then run

```bash
# starting from this directory
pushd ../../../dependencies/common/ ; ./install-overlay ; popd
```

**Note:** this is only meant to be run on Linux, since the user-service is a member of the PRO feature set, which only supports Linux-based operating systems.

## Building 

The build process is part of the CMake tool-chain for Workbench, so you generally shouldn't need to build it separately. If you do, though, run

```
cmake -B ./build .
```

and then produce the `workbench-user-service` executable with the following

```bash
cmake --build ./build --config Debug --target user-service-build --
```
