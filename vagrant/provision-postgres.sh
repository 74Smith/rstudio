#!/usr/bin/env bash

# install postgresql package
apt-get install -y postgresql

# set up postgres authentication to allow password auth
cp ./pg_hba.conf /etc/postgresql/12/main/pg_hba.conf

# set up postgres to listen to all addresses (so we can connect from other load balanced nodes)
echo "# RStudio Workbench" >> /etc/postgresql/12/main/postgresql.conf
echo "listen_addresses = '*'" >> /etc/postgresql/12/main/postgresql.conf

# create role that can create a database
sudo -i -u postgres psql -c "CREATE ROLE rstudio CREATEDB LOGIN PASSWORD 'rstudio';"

# create database
sudo -i -u postgres psql -c "CREATE DATABASE rstudiodb WITH OWNER = rstudio;"

# restart postgres to pick up config changes
sudo systemctl restart postgresql

# set RStudio to use the new configuration
sudo ./provision-postgres-client.sh

# configure primary machine as a database client, too
ssh -i /rstudio/vagrant/vagrant_key_rsa -o StrictHostKeyChecking=no vagrant@192.168.55.101 "sudo /rstudio/vagrant/provision-postgres-client.sh" 

