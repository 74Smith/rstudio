How to Launch a Small Slurm Cluster with RStudio
================================================

Warning: Following these instructions will create new users on the host machine. The intention is for RSP to run on the host machine and connect to the slurm cluster running on the vagrant machines. It will also modify the hosts `/etc/fstab` so that the new users will have their home folders provided by the nfs server running on one of the vagrant machines.

1. Copy a valid RStudio Pro license file with launcher enabled to this folder.
2. Run `./start_slurm_cluster`.
    a. Automatically created users have the same password as their username.
    b. To skip building RStudio, add `BUILD_RSTUDIO_PKG=0` before the command.
    c. To skip building just the GWT components add `GWT_BUILD=0` before the command.
    d. To use a debug build add `CMAKE_BUILD_TYPE=Debug` before the command.
3. To incorporate changes to the RStudio Launcher Slurm plugin, or changes to the launcher configuration, slurm launcher configuration, or slurm launcher user profiles configuration, run `./restart_slurm_cluster <path/to/cpp-build> [0|1]`. The second parameter chooses whether to copy the debug symbols or not (0 for no, 1 for yes).
4. Access rstudio server by navigating to 10.0.0.3:8787 in a broswer of your choice.
5. If you have issues updating root's ssh key to 10.0.0.3 after running the script more than once, try adding the following to `/root/.ssh/config`. This is not secure, so it's important to only do it for 10.0.0.3 and not a pattern or `*`.    
```
Host 10.0.0.3
    StrictHostChecking=no
    UserKnownHostsFile=/dev/null
```

If you've run this script before, run `./cleanup_cluster` before re-running the script.

Note: There should only be one `.lic` and `.deb` file in this folder. Results will be unpredictable if not.