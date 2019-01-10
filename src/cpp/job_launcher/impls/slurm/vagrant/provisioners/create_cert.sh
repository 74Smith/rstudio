#!/bin/bash

# Get IP address for control node.
CONTROL_EIP=$(cat /rstudio/.vagrant/machines/control/aws/elastic_ip | rev | cut -d '"' -f 2 | rev)
DOMAIN="ec2-"$(echo $CONTROL_EIP | tr "." "-")".us-west-2.compute.amazonaws.com"

# Create the certificate and key.
echo "Creating certificate and key..."
openssl req -x509 -newkey rsa:4096 -keyout slurm_cluster.key -out slurm_cluster.crt -days 365 -nodes -sha256 -subj "/CN=$DOMAIN/subjectAltName=DNS.1=$CONTROL_EIP/"
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to create a certificate and key file: $STATUS"
    exit $STATUS
fi

mkdir -p /var/certs && \
mv slurm_cluster.key /var/certs/slurm_cluster.key && \
mv slurm_cluster.crt /var/certs/slurm_cluster.crt && \
chmod 600 /var/certs/slurm_cluster.key && \
chmod 600 /var/certs/slurm_cluster.crt
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to move and adjust permissions on certificate and key file: $STATUS"
    exit $STATUS
fi
echo "Done."
