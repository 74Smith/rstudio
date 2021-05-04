#!/usr/bin/env bash

# Instructions for using this script
# ----------------------------------
# This script configures a Vagrant instance of RStudio Workbench to use a
# secure (SSL) connection; it generates an SSL certificate and directs
# RStudio Workbench to use it. 
#
# 
# 1. Start with a working RStudio Workbench box
#
# 2. Shut down RStudio Workbench on the box
#
# 3. Run this script manually as superuser on the box (sudo ./provision-ssh.sh)
#
# 4. Bring up RStudio Workbenceh
#
# 5. Configure your browser to trust the certificate, e.g.
# 
#    https://stackoverflow.com/questions/7580508/getting-chrome-to-accept-self-signed-localhost-certificate
#
# The certificate will be signed by the root CA certificate
# rstudio-pro/vagrant/vagrant.internal.pem; on MacOS you can drag this file
# into your login keychain's Certificates area to trust it.
#
# The certificate intentionally does not name an IP address; once installed,
# use an address like the following in your web browser:
#
# https://rsw-primary.vagrant.internal:8787/
# https://rsw-balanced.vagrant.internal:8787/
#
# This will require editing your hosts file; see the `hosts` file in this repo
# for an example.

CERT_FOLDER=/var/certs

# create folder for hosting certs
mkdir -p $CERT_FOLDER

# compute domain name from hostname
DOMAIN_NAME=$(hostname).vagrant.internal
HOSTNAME=$(hostname)
echo "Creating self-signed certificate for $DOMAIN_NAME..."

# compute paths for various certificate files
CERT_FILE=$CERT_FOLDER/$HOSTNAME.cert
CERT_KEY=$CERT_FOLDER/$HOSTNAME.key
CERT_REQ=$CERT_FOLDER/$DOMAIN_NAME.csr
CERT_EXT=$CERT_FOLDER/$DOMAIN_NAME.ext

# generate a private key
openssl genrsa -out $CERT_KEY 2048

# create a certificate-signing request (CSR)
openssl req \
    -new \
    -key $CERT_KEY \
    -subj "/C=US/ST=Washington/L=Seattle/O=RStudio/CN=$DOMAIN_NAME" \
    -out $CERT_REQ

# create a config file for the extensions
>$CERT_EXT cat <<-EOF
authorityKeyIdentifier=keyid,issuer
basicConstraints=CA:FALSE
keyUsage = digitalSignature, nonRepudiation, keyEncipherment, dataEncipherment
subjectAltName = @alt_names
[alt_names]
DNS.1 = $DOMAIN_NAME
EOF

# create the signed certificate
openssl x509 -req \
    -in $CERT_REQ \
    -CA vagrant.internal.pem  \
    -CAkey vagrant.internal.key \
    -CAcreateserial \
    -out $CERT_FILE \
    -days 825 \
    -sha256 \
    -extfile $CERT_EXT

# apply restrictive permissions
chmod 600 $CERT_KEY $CERT_FILE

# auto update config file
echo ssl-enabled=1 >> /etc/rstudio/rserver.conf
echo ssl-certificate-key=$CERT_KEY >> /etc/rstudio/rserver.conf
echo ssl-certificate=$CERT_FILE >> /etc/rstudio/rserver.conf

# add the root CA to the system CA store
mkdir -p /usr/local/share/ca-certificates/extra
openssl x509 \
    -in vagrant.internal.pem \
    -inform PEM \
    -out /usr/local/share/ca-certificates/extra/vagrant.internal.crt
sudo update-ca-certificates

# continue to use port 8787 (using SSL changes the default) to avoid breaking
# Vagrant port mapping
echo www-port=8787 >> /etc/rstudio/rserver.conf


