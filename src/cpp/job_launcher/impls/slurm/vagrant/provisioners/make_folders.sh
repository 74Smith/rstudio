#!/bin/bash

mkdir -p /var/lib/munge \
&& mkdir -p /var/log/munge \
&& mkdir -p /var/run/munge \
&& mkdir -p /etc/munge \
&& chown -R slurm:slurm /etc/munge \
    /var/lib/munge \
    /var/log/munge \
    /var/run/munge \
&& mkdir -p /etc/munge \
&& cd ../.. \
&& cp /rstudio/munge.key /etc/munge/munge.key \
&& chown slurm:slurm /etc/munge/munge.key \
&& chmod 400 /etc/munge/munge.key