#!/usr/bin/env bash

if [ "$#" != "2" ] ; then
  echo "Usage: $0 <code-server-dir> <resource-dir-with-rsLoginCheck.js>"
  exit 1
fi

CODE_SERVER_DIR=$1
RESOURCES_DIR=$2

# Install the javascript to perform the login check and patch it into the main workbench.html page
HTML_DIR=${CODE_SERVER_DIR}/lib/vscode/out/vs/code/browser/workbench
INDEX_FILE="${HTML_DIR}/workbench.html"
LOGIN_SCRIPT_CODE="<script src=\"{{WORKBENCH_WEB_BASE_URL}}/out/vs/code/browser/workbench/rsLoginCheck.js\"></script>"
JS_FILENAME="rsLoginCheck.js"

if cp -f ${RESOURCES_DIR}/${JS_FILENAME} $HTML_DIR/$JS_FILENAME ; then
   if grep -q $JS_FILENAME $INDEX_FILE ; then
      echo "-- Workbench login check already installed"
   else
      echo "-- Installing workbench login script"
      sed -i "s?</html>?\t${LOGIN_SCRIPT_CODE}\n</html>?" $INDEX_FILE
   fi
else
   echo "** Error installing login check file with command: 'cp ${RESOURCES_DIR}/${JS_FILENAME} $HTML_DIR/$JS_FILENAME'"
   exit 1
fi
