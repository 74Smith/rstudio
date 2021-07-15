How to Launch a Small Slurm Cluster with RStudio
================================================
Warning: Following these instructions will create new users on the host machine. The intention is for RSP to run on the host machine and connect to the slurm cluster running on the vagrant machines. It will also modify the hosts `/etc/fstab` so that the new users will have their home folders provided by the nfs server running on one of the vagrant machines.

Support for AWS
===============
If you are going to use the AWS provider, you must install the vagrant-aws plugin and a dummy AWS box before you can launch the cluster. This should only need to be done once per machine. To do this, follow the steps below:

1. Run `vagrant plugin install vagrant-aws` to install the vagrant-aws plugin.
2. Run `vagrant box add aws https://github.com/mitchellh/vagrant-aws/raw/master/dummy.box` to add the box. The name of the box (`aws`) is important because the vagrantfile refers to the box by name.

Configuring the Scripts
=======================
To use the scripts, you will need to configure the local RSP port. To use `aws` provider, you will need to provide details such as your AWS access token and secret token. This is done by creating a YAML file (`vagrant-conf.yml`) in the vagrant directory. The file has the following format:

```YAML
owner: <your email address, for rs:owner tag>
project: <your project, e.g. ide, for rs:project tag>
env: <your project environment, e.g. qa, for rs:environment tag>
access-key: <aws access token>
secret-key: <aws secret token>
ami: <the ID of the AMI to use>
region: <the AWS region (e.g. us-west-2)>
subnet: <the ID of the subnet to use. This will control the VPC. (e.g. subnet-12345...)>
security-group: <the ID of the security group to use. e.g. (sg-12345...). A comma separated list may be provided>
keypair: <the name of the AWS Key Pair to use for these machines>
private-key: <the SSH private key for accessing the machines>
local-rsp-port: <port used for RSP on the local machine>
provisioner: <currently supports (aws|virtualbox)>
rsp-build-type: <optional, changes the CMAKE_BUILD_TYPE (e.g. Debug)>
first-uid: <optional - users created are given sequential UIDs starting here. Default = 6000>
build-rsp: <(0|1) - optional, default = 1>
build-gwt: <(0|1) - optional, default = 1. If build-rsp == 1, setting this to 0 will disable the gwt portion of the package build.>
```

The `local-rsp-port` and `provisioner` fields are always required and the `private-key` field may optionally be provided for any provisioner. All of the fields are required for the AWS provisioner.

Launching the Cluster
=====================
1. Copy a valid RStudio Pro license file with launcher enabled to this folder.
2. Configure vagrant-conf.yml as desired (see "Configuring the Scripts" below).
3. Run `./start_slurm_cluster`.
    a. Automatically created users have the same password as their username.
    b. Only one cluster can be running on a given host regardless of provider. 
    c. Only one `aws` provided cluster can be running per AWS VPN.
4. To incorporate changes to the RStudio Launcher Slurm plugin, or changes to the launcher configuration, slurm launcher configuration, or slurm launcher user profiles configuration, run `./restart_slurm_cluster <path/to/cpp-build> [0|1]`. The second parameter chooses whether to copy the debug symbols or not (0 for no, 1 for yes).
5. Access rstudio server by navigating to 10.0.0.3 in a broswer of your choice. (When using AWS as a vagrant provider, use the public IP of the control node instead).
6. Alternately, you can configure the Slurm Launcher Plugin to connect to the `control` node by installing slurm locally and configuring the local `s` tools (e.g. `scontrol`, `sinfo`) to connect to the `control` node RStudio Server locally. This can usually be done by copying the same `slurm.conf` file to your local `/usr/local/etc/` folder.

Restarting the Cluster
======================
If you've made changes to `rstudio-slurm-launcher` and you wish to propogate them to the vagrant cluster without destroying and recreating everything, you can run `./restart_slurm_cluster <path/to/your/build/directory> [0|1]`. The second paramater tells the script whether or not to attempt to copy debugging symbols as well.

Cleaning up the Cluster
=======================
Because these scripts make changes to your local machine, it is advisable to use the `./cleanup_slurm_cluster` script to tear down the cluster. This will ensure that all modifications to the local machine are safely undone.

Troubleshooting
===============

* If you have issues updating root's ssh key to 10.0.0.3 after running the script more than once, try adding the following to `/root/.ssh/config`. This is not secure, so it's important to only do it for 10.0.0.3 and not a pattern or `*`.    
```
Host 10.0.0.3
    StrictHostChecking=no
    UserKnownHostsFile=/dev/null
```
* If one of the machine fails to get packages from apt-get (e.g. `gcc`), destroy the node with `vagrant destroy <node name>` and then re-run the `./start_slurm_cluster` script.
* If you fail to create an SSH key for root, you can skip it if you don't intended to use root as the only ssh-ing user (one of the Slurm Plugin configurations). Otherwise follow the instructions to remove the old entry from the known hosts file.

* If you restart the machine you launched vagrant with, you may need to re-run `./provisioners/start_reverse_proxies.sh`.

* If you are running RSP locally and you get the error that launcher jobs are not configured properly, try checking that all the reverse proxies are running (e.g. via `ps aux | grep ssh`). If any are missing you can restart them by running `./provisioners/start_reverse_proxies.sh <host> <ssh private key> <RSP port>`.

Note: There should only be one `.lic` and `.deb` file in this folder. Results will be unpredictable if not.
