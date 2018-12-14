# install NFS server and export user home directories
apt-get update
apt-get install -y nfs-kernel-server
echo "/rstudio-test/slurm/home   *(rw,sync,no_root_squash)" >> /etc/exports
service nfs-kernel-server start

# replace user home directories on slurm machines
for node in {"control","node1","node2","node3"}; do
    ssh -i "/rstudio/.vagrant/machines/$node/virtualbox/private_key" -o UserKnownHostsFile=/dev/null -o StrictHostKeyChecking=no "vagrant@$node" "sudo /rstudio/provisioners/provision_nfs_client.sh"
done
