#!/usr/bin/env bash

# Instructions for using this script
# ----------------------------------
# This script configures a Vagrant instance of RStudio Server Pro to use a
# secure (SSL) connection; it generates a self-signed certificate and directs
# RStudio Server Pro to use it. 
#
# 1. Start with a working instance of the 'primary' box
# 2. Shut down RStudio Server on the box
# 3. Run this script manually as superuser on the box (sudo ./provision-ssh.sh)
# 4. Bring up RStudio Server 
# 5. Configure your browser to trust the self-signed certificate, e.g.
#    https://stackoverflow.com/questions/7580508/getting-chrome-to-accept-self-signed-localhost-certificate

CERT_FOLDER=/var/certs
CERT_FILE=$CERT_FOLDER/rstudio-server.cert
CERT_KEY=$CERT_FOLDER/rstudio-server.key

# create folder for hosting certs
mkdir -p $CERT_FOLDER

# create a self-signed certificate 
openssl req \
    -new \
    -newkey rsa:2048 \
    -days 365 \
    -nodes \
    -x509 \
    -subj "/C=US/ST=Washington/L=Seattle/O=RStudio/CN=localhost" \
    -keyout $CERT_KEY \
    -out $CERT_FILE

# apply restrictive permissions
chmod 600 $CERT_KEY $CERT_FILE

# auto update config file
echo ssl-enabled=1 >> /etc/rstudio/rserver.conf
echo ssl-certificate-key=$CERT_KEY >> /etc/rstudio/rserver.conf
echo ssl-certificate=$CERT_FILE >> /etc/rstudio/rserver.conf

# continue to use port 8787 (using SSL changes the default) to avoid breaking
# Vagrant port mapping
echo www-port=8787 >> /etc/rstudio/rserver.conf


