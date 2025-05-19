#!/bin/bash

echo "Copying files from /usr/lib/rstudio-server to /mnt/init"
time cp -r /usr/lib/rstudio-server/* /mnt/init
