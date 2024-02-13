#!/usr/bin/env bash

SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")"; pwd -P)

export RSTUDIO_DEVELOPMENT_BUILD="1"
export GWT_BUILD="0"
export CMAKE_BUILD_TYPE="Debug"
export MAKEFLAGS="-j8"

if command -v ninja &> /dev/null; then
	export CMAKE_GENERATOR="Ninja"
fi

ROOT="$(cd "$(dirname ${BASH_SOURCE[0]})"; cd ..; pwd -P)"
echo "Project root: ${ROOT}"

"${SCRIPT_DIR}/iterate-pro.sh"             \
	--www-local-path="${ROOT}/src/gwt/www" \
	--www-use-emulated-stack=1

