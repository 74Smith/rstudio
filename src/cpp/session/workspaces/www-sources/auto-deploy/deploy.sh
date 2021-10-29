#!/bin/bash

# copy built files to local install
LIB_RSTUDIO="/usr/lib/rstudio-server/"
LIB_WWW_WORKSPACES="${LIB_RSTUDIO}www-workspaces/"

if [[ ! -d "$LIB_RSTUDIO" ]]; 
then 
   printf "$LIB_RSTUDIO not found\n"
   exit 1 
fi

if [[ -d "$LIB_WWW_WORKSPACES" ]]; 
then
   printf "Removing old www-workspaces folder at $LIB_WWW_WORKSPACES\n"
   rm -rf "$LIB_WWW_WORKSPACES"
fi

printf "Copying new files to $LIB_WWW_WORKSPACES\n\n"
cp -R ../../www-workspaces "$LIB_RSTUDIO"
