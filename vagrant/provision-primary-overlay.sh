#!/usr/bin/env bash

# install unixodbc for drivers
sudo apt-get install -y unixodbc unixodbc-dev

# ubuntu unixodbc is missing this script, so we keep a copy
sudo cp odbc_config /usr/bin

# download and install Pro drivers
wget -O /tmp/odbc-install.sh https://s3-us-west-2.amazonaws.com/rstudio-odbc/7C152C12/odbc-install.sh 
chmod o+x /tmp/odbc-install.sh
sudo touch /etc/odbcinst.ini
sudo /tmp/odbc-install.sh --eula --odbcinst /etc/odbcinst.ini

