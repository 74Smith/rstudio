#!/bin/bash

PKEY_PATH=$1
if [[ -z $2 ]]; then
    SSH_USER="vagrant"
else
    SSH_USER=$2
fi

# install NFS server and export user home directories
apt-get update
apt-get install -y nfs-kernel-server

# Update the mountd port
sudo sh -c 'sed /RPCMOUNTDOPTS/d /etc/default/nfs-kernel-server > /etc/default/nfs-kernel-server.bak'
sudo sh -c 'cat /etc/default/nfs-kernel-server.bak > /etc/default/nfs-kernel-server'
echo 'RPCMOUNTDOPTS="--port 54321"' >> /etc/default/nfs-kernel-server

echo "/rstudio-test/slurm/home   *(rw,sync,no_root_squash)" >> /etc/exports
exportfs -a
service nfs-config restart
service nfs-kernel-server restart

# replace user home directories on slurm machines
for node in {"control","node1","node2","node3","rsp"}; do
    if [[ -z $1 ]]; then
        PKEY_PATH="/rstudio/.vagrant/machines/$node/virtualbox/private_key"
    fi
    echo ssh -i $PKEY_PATH -o UserKnownHostsFile=/dev/null -o StrictHostKeyChecking=no "$SSH_USER@$node" "sudo /rstudio/provisioners/provision_nfs_client.sh"
    ssh -i $PKEY_PATH -o UserKnownHostsFile=/dev/null -o StrictHostKeyChecking=no "$SSH_USER@$node" "sudo /rstudio/provisioners/provision_nfs_client.sh"
done
