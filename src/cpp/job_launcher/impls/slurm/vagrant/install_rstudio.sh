#!/bin/bash
# Install RStudio dependencies. 
echo "Getting RSP package and license..."
ROOTPATH="/vagrant/"
INSTALLER=$(ls /vagrant/ | grep .deb)
if [[ $? -ne 0 || $INSTALLER == "" ]]; then
    echo "Cannot find RSP package."
    exit 1
fi
LICENSE=$(ls /vagrant/ | grep .lic)
if [[ $? -ne 0 || $LICENSE == "" ]]; then
    echo "Cannot find RSP license."
    exit 1
fi
echo "Done."

TO_INSTALL=("libclang-3.8-dev" "libclang-common-3.8-dev" "libclang-dev" "libclang1-3.8" "libdbi1" "libllvm3.8" "libobjc-5-dev" "libobjc4" "librrd4" "libuser1" "rrdtool")
echo "Installing ${TO_INSTALL[@]}..."
apt-get update && \
apt-get install ${TO_INSTALL[@]}
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to install packages: $STATUS"
    exit $STATUS
fi
echo "Done."

echo "Installing RStudio Server Pro..."
dpkg -i $ROOTPATH$INSTALLER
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
cp "/vagrant/launcher.conf" "/etc/rstudio/launcher.conf"
if [[ $? -ne 0 ]]; then
    echo "Cannot copy the configuration file to /etc/rstudio."
    exit 1
fi
rstudio-server restart
STATUS=$?
if [[ $? -ne 0 ]]; then
    echo "Unable to restart the server: $STATUS. Testing config: "
    rstudio-server test-config
    exit $STATUS
fi
echo "Done."