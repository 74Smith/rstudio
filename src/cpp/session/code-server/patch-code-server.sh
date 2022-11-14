#!/usr/bin/env bash

if [ "$#" != "2" ] ; then
  echo "Usage: $0 <code-server-dir> <resource-dir-with-rsLoginCheck.js>"
  exit 1
fi

CODE_SERVER_DIR=$1
OUT_DIR=$2

# Install the javascript to perform the login check and patch it into the main workbench.html page
HTML_DIR=${CODE_SERVER_DIR}/lib/vscode/out/vs/code/browser/workbench
SRC_FILE="${HTML_DIR}/workbench.html"
OUT_FILE="${OUT_DIR}/workbench.html"
LOGIN_SCRIPT_CODE="<script src=\"{{WORKBENCH_WEB_BASE_URL}}/out/vs/code/browser/workbench/rsLoginCheck.js\"></script>"

echo "-- Creating workbench login script: ${OUT_FILE}"
sed -r "s?</html>?\\t${LOGIN_SCRIPT_CODE}\n</html>?" $SRC_FILE > $OUT_FILE
