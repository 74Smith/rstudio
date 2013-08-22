## User Limits with cgroups

Linus control groups (cgroups) are a powerful mechanism for limiting the resource usage of process groups. With cgroups administrators can establish user or group level relative priorities for CPU usage, restrictions on CPU usage to a subset of available cores, and limits on the use of both physical and virtual memory.

Note that all of the capabilities of cgroups are available only more recent versions of the Linux kernel. Therefore, the following are the minimum operating system requirements for using cgroups:

- Debian 7
- Ubuntu 12.04
- RedHat/CentOS 6

Additional conceptual and technical background on cgroups are available here:

- [https://access.redhat.com/site/documentation/en-US/Red_Hat_Enterprise_Linux/6/html/Resource_Management_Guide/ch01.html](https://access.redhat.com/site/documentation/en-US/Red_Hat_Enterprise_Linux/6/html/Resource_Management_Guide/ch01.html)
- [http://manpages.ubuntu.com/manpages/lucid/man5/cgrules.conf.5.html](http://manpages.ubuntu.com/manpages/lucid/man5/cgrules.conf.5.html)
- [http://manpages.ubuntu.com/manpages/lucid/man5/cgconfig.conf.5.html](http://manpages.ubuntu.com/manpages/lucid/man5/cgconfig.conf.5.html)


### Enabling cgroups

RStudio Server can automatically apply cgroup-based limitations to R sessions using the `pam_cgroup` module. To use this module you need to first install it as follows:

**Debian/Ubuntu**

```bash
$ sudo apt-get install libpam-cgroup
```

**RedHat/CentOS**

```bash
$ sudo yum install libcgroup-pam
$ sudo chkconfig cgconfig on
```

Next, you need to add the `pam_cgroup` module to the R session PAM profile (either the default `/etc/pam./su` profile or a custom one if it's defined). For example:

*/etc/pam.d/rstudio-session*

```ini
session    optional   pam_cgroup.so
```

### Configuring cgroups


On RedHat/CentOS, you need to restart the `cgconfig` service after making changes to `/etc/cgconfig.conf`. You can do this as follows:

```bash
$ sudo service cgconfig restart
```



