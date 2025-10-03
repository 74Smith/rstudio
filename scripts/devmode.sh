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


# Set up error / exit handler
on-exit () {

	if [ -n "${ANT_PID}" ]; then
		section "Stopping GWT Code Server"
		kill "${ANT_PID}" 2> /dev/null
		wait "${ANT_PID}" 2> /dev/null
	fi

	if [ -n "${LAUNCHER_PID}" ]; then
		section "Stopping RStudio Launcher"
		kill "${LAUNCHER_PID}" 2> /dev/null
		wait "${LAUNCHER_PID}" 2> /dev/null
	fi

}

trap on-exit EXIT INT TERM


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

section "Starting GWT Code Server"
pushd "${RSTUDIO_PROJECT_ROOT}/src/gwt"

ANT_FIFO=/tmp/ant-devmode.$$
mkfifo "${ANT_FIFO}"
ant devmode > "${ANT_FIFO}" 2>&1 &
ANT_PID="$!"

while read -r line < "${ANT_FIFO}"; do
	echo "${line}"
	if [[ "${line}" =~ "The code server is ready" ]]; then
		break
	fi
done

popd

section "Starting RStudio Launcher"
sudo /usr/lib/rstudio-server/bin/rstudio-launcher &
LAUNCHER_PID="$!"
if ! kill -0 "${LAUNCHER_PID}"; then
	echo "Error starting RStudio Launcher [exit code $?]"
	exit 1
fi
echo "-- RStudio Launcher is running [pid=${LAUNCHER_PID}]"

section "Starting RStudio Workbench"
rm -rf /tmp/rstudio-devmode/gwt/www/rstudio
cp -R "${RSTUDIO_PROJECT_ROOT}/src/gwt/www/rstudio" "/tmp/rstudio-devmode/gwt/www/rstudio"
sudo /usr/lib/rstudio-server/bin/rserver            \
    --server-daemonize=0                            \
	--www-local-path="/tmp/rstudio-devmode/gwt/www" \
	--www-use-emulated-stack=1

