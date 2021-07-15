#!/bin/bash

# Install RStudio dependencies. 
echo "Getting RSP package and license..."
ROOTPATH="/rstudio/"
INSTALLER=$(ls $ROOTPATH | grep .deb)
if [[ $? -ne 0 || $INSTALLER == "" ]]; then
    echo "Cannot find RSP package."
    exit 1
fi
LICENSE=$(ls $ROOTPATH | grep .lic)
if [[ $? -ne 0 || $LICENSE == "" ]]; then
    echo "Cannot find RSP license."
    exit 1
fi
echo "Done."

echo "Installing RStudio Server Pro..."
gdebi --n $ROOTPATH$INSTALLER
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to install RSP: $STATUS"
    exit $STATUS
fi
echo "Done."

echo "Activating RSP..."
rstudio-server license-manager activate-file $ROOTPATH$LICENSE
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to activate RSP: $STATUS"
    exit $STATUS
fi
echo "Done."

echo "Updating configuration..."
cp $ROOTPATH"launcher.conf" "/etc/rstudio/launcher.conf" && \
cp $ROOTPATH"rserver.conf" "/etc/rstudio/rserver.conf" && \
cp $ROOTPATH"jupyter.conf" "/etc/rstudio/jupyter.conf" && \
cp $ROOTPATH"launcher.slurm.conf" "/etc/rstudio/launcher.slurm.conf"
if [[ $? -ne 0 ]]; then
    echo "Cannot copy the configuration files to /etc/rstudio."
    exit 1
fi
echo "Done."

echo "Restarting RStudio Server Pro..."
rstudio-server restart
rstudio-server status
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Unable to restart the server: $STATUS. Testing config: "
    rstudio-server test-config
    exit $STATUS
fi
echo "Done."

echo "Starting RStudio Launcher..."
rstudio-launcher start
rstudio-launcher status
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Unable to start the launcher: $STATUS. Trying manually: "
    /usr/lib/rstudio-launhcer
    exit $STATUS
fi
echo "Done."
