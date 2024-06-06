#!/bin/bash

# check for default deploy directory
LIB_RSTUDIO="/usr/lib/rstudio-server/"
LIB_WWW_WORKSPACES="${LIB_RSTUDIO}www-workspaces/"

if [[ ! -d "$LIB_RSTUDIO" ]]; 
then 
   printf "$LIB_RSTUDIO not found\n"
   exit 1 
fi

echo $(which node)

# build project
node ./webpack-build.mjs $@

# copy built files to local install
if [[ -d "$LIB_WWW_WORKSPACES" ]]; 
then
   printf "Removing old www-workspaces folder at $LIB_WWW_WORKSPACES\n"
   sudo rm -rf "$LIB_WWW_WORKSPACES"
fi

printf "Copying new files to $LIB_WWW_WORKSPACES\n\n"
CURR_USER=$(whoami)
CURR_OWNER=$(ls -ld $LIB_RSTUDIO | awk '{print $3}')
if [[ "$CURR_USER" != "$CURR_OWNER" ]]; 
then
   sudo cp -R ../www-workspaces "$LIB_RSTUDIO"
else
   cp -R ../www-workspaces "$LIB_RSTUDIO"
fi
