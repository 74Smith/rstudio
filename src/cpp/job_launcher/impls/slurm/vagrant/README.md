How to Launch a Small Slurm Cluster with RStudio
================================================

Warning: Following these instructions will create new users on the host machine. The intention is for RSP to run on the host machine and connect to the slurm cluster running on the vagrant machines. It will also modify the hosts `/etc/fstab` so that the new users will have their home folders provided by the nfs server running on one of the vagrant machines.

1. Copy a valid RStudio Pro license file with launcher enabled to this folder.
2. Run `./start_slurm_cluster`.
    a. Automatically created users have the same password as their username.
    b. To skip building RStudio, add `BUILD_RSTUDIO_PKG=0` before the command.
    c. To skip building just the GWT components add `GWT_BUILD=0` before the command.
    d. To use a debug build add `CMAKE_BUILD_TYPE=Debug` before the command.
    e. To change the provider, add `PROVIDER=<provider name>` before the command. Currently supported providers are `virtualbox` (default) and `aws`. Note that only one cluster can be running on a given host regardless of provider. Only one `aws` provided cluster can be running per AWS VPN.
3. To incorporate changes to the RStudio Launcher Slurm plugin, or changes to the launcher configuration, slurm launcher configuration, or slurm launcher user profiles configuration, run `./restart_slurm_cluster <path/to/cpp-build> [0|1]`. The second parameter chooses whether to copy the debug symbols or not (0 for no, 1 for yes).
4. Access rstudio server by navigating to 10.0.0.3 in a broswer of your choice. (When using AWS as a vagrant provider, use the public IP of the control node instead).
5. Alternately, you can configure the Slurm Launcher Plugin to connect to the `control` node via SSH and start RStudio Server locally.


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

Note: There should only be one `.lic` and `.deb` file in this folder. Results will be unpredictable if not.