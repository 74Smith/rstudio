#!/bin/bash

echo "Stopping RStudio Server Pro..."
rstudio-server stop
rstudio-launcher stop
echo "Done."