#!/usr/bin/env bash

if [ "$#" != "4" ] ; then
  echo "Usage: $0 <session-src-dir> <code-server-dir> <resource-dir-with-rsLoginCheck.js> <node-exe-path>"
  exit 1
fi

SESSION_SRC_DIR=$1
CODE_SERVER_DIR=$2
OUT_DIR=$3
NODE_PATH=$4

if [ ! -d "$CODE_SERVER_DIR" ] ; then
   echo "Patch code server not running as code-server is not installed: $CODE_SERVER_DIR"
   exit 0
fi

# Install the javascript to perform the login check and patch it into the main workbench.html page
HTML_DIR=${CODE_SERVER_DIR}/lib/vscode/out/vs/code/browser/workbench
SRC_FILE="${HTML_DIR}/workbench.html"
OUT_FILE="${OUT_DIR}/workbench.html"
SRC_JSFILE=${SESSION_SRC_DIR}/code-server/rsLoginCheck.js
OUT_JSFILE=${OUT_DIR}/rsLoginCheck.js
LOGIN_SCRIPT_CODE="<script src=\"{{WORKBENCH_WEB_BASE_URL}}/out/vs/code/browser/workbench/rsLoginCheck.js\"></script>"

echo "-- Creating workbench login script: ${OUT_FILE}"
sed -r "s?</html>?\\t${LOGIN_SCRIPT_CODE}\n</html>?" $SRC_FILE > $OUT_FILE
cp ${SRC_JSFILE} $OUT_JSFILE
echo "-- Updating code server version from: $(${CODE_SERVER_DIR}/lib/node --version) to $(${NODE_PATH} --version)"
# This is done via an install target in the cmake overlay now to fix permissions problem with this approach
#cp ${NODE_PATH} ${CODE_SERVER_DIR}/lib/node
