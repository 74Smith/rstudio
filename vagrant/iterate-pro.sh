#!/usr/bin/env bash

set +e

sudo rstudio-server stop 2>/dev/null
sudo apt-get  remove -y rstudio-server 2>/dev/null

./make-server-package DEB
sudo dpkg -i build-Server-DEB/rstudio-server*-pro-99.9.9-amd64.deb
sudo rstudio-server stop

sudo /usr/lib/rstudio-server/bin/rserver --server-daemonize=0

