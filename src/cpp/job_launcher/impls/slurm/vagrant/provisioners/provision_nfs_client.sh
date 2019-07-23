#!/bin/bash

# Check if the directory is already mounted (useful for the local machine), and skip if it is.
STATRES=$(stat -f -L -c %T /rstudio-test/slurm/home)
if [[ $STATRES == "nfs" ]]; then
    exit 0
fi

# install packages for NFS dependencies
apt-get install -y nfs-common

# clean up existing user home directories if present
rm -rf /rstudio-test/slurm/home
mkdir -p /rstudio-test/slurm/home 

# inject mount coummand into fstab and remount
echo "slurmnfs:/rstudio-test/slurm/home /rstudio-test/slurm/home nfs rsize=8192,wsize=8192,timeo=14,intr,nfsvers=3,acl,local_lock=all" >> /etc/fstab
mount -a 
