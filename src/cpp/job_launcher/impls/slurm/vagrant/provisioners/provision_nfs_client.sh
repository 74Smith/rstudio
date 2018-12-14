# install packages for NFS dependencies
apt-get install -y nfs-common

# clean up existing user home directories if present
rm -rf /rstudio-test/slurm/home
mkdir -p /rstudio-test/slurm/home 

# inject mount coummand into fstab and remount
echo "10.0.0.7:/rstudio-test/slurm/home /rstudio-test/slurm/home nfs rsize=8192,wsize=8192,timeo=14,intr,nfsvers=3,acl" >> /etc/fstab
mount -a 
