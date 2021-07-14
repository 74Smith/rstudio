#!/bin/bash

PKEY_PATH=$1
if [[ -z $2 ]]; then
    SSH_USER="vagrant"
else
    SSH_USER=$2
fi

# replace user home directories on slurm machines
echo "Restarting NFS on other machines..."
for node in {"control","node1","node2","node3","rsp"}; do
    if [[ -z $1 ]]; then
        PKEY_PATH="/rstudio/.vagrant/machines/$node/virtualbox/private_key"
    fi
    echo ssh -i $PKEY_PATH -o UserKnownHostsFile=/dev/null -o StrictHostKeyChecking=no "$SSH_USER@$node" "sudo /rstudio/provisioners/provision_nfs_client.sh"
    ssh -i $PKEY_PATH -o UserKnownHostsFile=/dev/null -o StrictHostKeyChecking=no "$SSH_USER@$node" "sudo /rstudio/provisioners/provision_nfs_client.sh"
done
echo "Done."

