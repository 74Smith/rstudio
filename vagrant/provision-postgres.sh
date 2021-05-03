#!/usr/bin/env bash

# install postgresql package
apt-get install -y postgresql

# create role that can create a database
sudo -i -u postgres psql -c "CREATE ROLE rstudio CREATEDB LOGIN PASSWORD 'test';"

# create database
sudo -i -u postgres psql -c "CREATE DATABASE rstudiodb WITH OWNER = rstudio;"

