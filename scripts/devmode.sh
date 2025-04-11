#!/usr/bin/env bash

export RSTUDIO_PROJECT_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")"; cd ..; pwd -P)
source "${RSTUDIO_PROJECT_ROOT}/dependencies/tools/rstudio-tools.sh"

# Set up build options
export BUILD_DIR=/tmp/rstudio-devmode
export CMAKE_BUILD_TYPE="Debug"
export GWT_BUILD="0"
export GWT_COPY="0"
export RSTUDIO_BUILD_PACKAGE="0"
export RSTUDIO_DEVELOPMENT_BUILD="1"

if command -v ninja &> /dev/null; then
	export CMAKE_GENERATOR="Ninja"
fi

# Move to package directory
cd "${RSTUDIO_PROJECT_ROOT}/package/linux"

# Make a server package
section "Building RStudio Workbench"
./make-server-package DEB || {
    echo "Error building RStudio Workbench [exit status $?]"
    exit 1
}

section "Uninstalling RStudio Workbench"
info "You may be prompted for a password."
sudo rstudio-server stop 2>/dev/null
sudo rstudio-launcher stop 2>/dev/null
sudo apt-get remove -y rstudio-server 2>/dev/null
sudo rm -rf /usr/lib/rstudio-server

section "Installing RStudio Workbench"
cd "${BUILD_DIR}"
mkdir -p gwt/www
mkdir -p gwt/extras/rstudio/symbolMaps
cmake --install . --prefix "${BUILD_DIR}/install" || {
	echo "Error installing RStudio Workbench [exit code $?]"
	exit 1
}

sudo cp -R "${BUILD_DIR}/install" "/usr/lib/rstudio-server"

section "Starting RStudio Launcher"
sudo /usr/lib/rstudio-server/bin/rstudio-launcher &
LAUNCHER_PID="$!"
if ! kill -0 "${LAUNCHER_PID}"; then
	echo "Error starting RStudio Launcher [exit code $?]"
	exit 1
fi
echo "-- RStudio Launcher is running [pid=${LAUNCHER_PID}]"

on-exit () {
	section "Stopping RStudio Launcher"
	kill "${LAUNCHER_PID}" 2> /dev/null
	wait "${LAUNCHER_PID}" 2> /dev/null
}
trap on-exit EXIT INT TERM

section "Starting RStudio Workbench"
sudo /usr/lib/rstudio-server/bin/rserver                   \
    --server-daemonize=0                                   \
	--www-local-path="${RSTUDIO_PROJECT_ROOT}/src/gwt/www" \
	--www-use-emulated-stack=1

