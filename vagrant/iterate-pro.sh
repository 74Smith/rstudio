#!/usr/bin/env bash

set +e

sudo rstudio-server stop 2>/dev/null
sudo apt-get  remove -y rstudio-server 2>/dev/null

./make-server-package DEB
sudo dpkg -i build-Server-DEB/rstudio-server*-pro-99.9.9-amd64.deb
sudo rstudio-server stop

SCRIPTDIR=`dirname "$(readlink -f "$0")"`
CONFDEST=/usr/lib/rstudio-server/bin
sudo cp "${SCRIPTDIR}/rsp-pro-vagrant-dev.conf" ${CONFDEST}/rsp-pro-vagrant-dev.conf
sudo cp "${SCRIPTDIR}/rsp-pro-vagrant-rsession-dev.conf" ${CONFDEST}/rsp-pro-vagrant-rsession-dev.conf
sudo /usr/lib/rstudio-server/bin/rserver --config-file=${CONFDEST}/rsp-pro-vagrant-dev.conf

