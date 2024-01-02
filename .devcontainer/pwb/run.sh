#!/bin/bash

# Check IS_PRO environment variable
if [ "$IS_PRO" == "1" ]; then
  sudo rstudio-server start
  sudo rstudio-launcher start
fi

exec "$@"
