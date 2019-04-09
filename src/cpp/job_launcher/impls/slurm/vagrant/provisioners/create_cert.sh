#!/bin/bash

if [[ -z $1 ]]; then 
    echo "Error: no host specified for ca-certificate generation."
    exit 1
else
    HOST=$1
fi
if [[ -z $2 ]]; then
    echo "Warning: SSH Key not set."
else
    KEYFILE="-i $2"
fi
if [[ -z $3 ]]; then
    echo "Warning: IP address not specified."
else
    SUBJECT_ALT_NAME="subjectAltName=DNS.1=$3/"
fi

# Create the certificate and key.
echo "Creating certificate and key..."
openssl req -x509 -newkey rsa:4096 -keyout slurm_cluster.key -out slurm_cluster.crt -days 365 -nodes -sha256 -subj "/CN=$HOST/${SUBJECT_ALT_NAME}O=RStudio"
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to create a certificate and key file: $STATUS"
    exit $STATUS
fi

ssh $KEYFILE ubuntu@$HOST 'sudo mkdir -p /var/certs'
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to create /var/certs directory: $STATUS"
    exit $STATUS
fi

scp $KEYFILE slurm_cluster.key ubuntu@$HOST:/rstudio/slurm_cluster.key && \
scp $KEYFILE slurm_cluster.crt ubuntu@$HOST:/rstudio/slurm_cluster.crt && \
ssh $KEYFILE ubuntu@$HOST 'sudo mv /rstudio/slurm_cluster.key /var/certs/' && \
ssh $KEYFILE ubuntu@$HOST 'sudo mv /rstudio/slurm_cluster.crt /var/certs/' && \
ssh $KEYFILE ubuntu@$HOST 'sudo chmod 600 /var/certs/slurm_cluster.key' && \
ssh $KEYFILE ubuntu@$HOST 'sudo chmod 600 /var/certs/slurm_cluster.crt'
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to move and adjust permissions on certificate and key file: $STATUS"
    exit $STATUS
fi
echo "Done."

echo "Updating RSP settings..."
ssh $KEYFILE ubuntu@$HOST 'echo "" | sudo tee -a /etc/rstudio/rserver.conf' && \
ssh $KEYFILE ubuntu@$HOST 'echo ssl-enabled=1 | sudo tee -a /etc/rstudio/rserver.conf' && \
ssh $KEYFILE ubuntu@$HOST 'echo ssl-certificate=/var/certs/slurm_cluster.crt | sudo tee -a /etc/rstudio/rserver.conf' && \
ssh $KEYFILE ubuntu@$HOST 'echo ssl-certificate-key=/var/certs/slurm_cluster.key | sudo tee -a /etc/rstudio/rserver.conf'
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to write the SSL settings to /etc/rstudio/rserver.conf: $STATUS"
    exit $STATUS
fi

ssh $KEYFILE ubuntu@$HOST 'sudo rstudio-server restart'
ssh $KEYFILE ubuntu@$HOST 'sudo rstudio-server status'
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to restart RSP with SSL configuration changes: $STATUS"
    exit $STATUS
fi
echo "Done." 

