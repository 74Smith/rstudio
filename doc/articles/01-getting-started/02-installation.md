## Installation

### Debian (6+) / Ubuntu (10.04+)

**Installing R**

RStudio requires a previous installation of R version 2.11.1 or higher. To install the latest version of R you should first add the CRAN repository to your system as described here:

- Debian: [http://cran.rstudio.com/bin/linux/debian/README.html](http://cran.rstudio.com/bin/linux/debian/README.html)
- Ubuntu: [http://cran.rstudio.com/bin/linux/ubuntu/README.html](http://cran.rstudio.com/bin/linux/ubuntu/README.html)

You can then install R using the following command:
  
```bash
$ sudo apt-get install r-base
```

NOTE: if you do not add the CRAN Debian or Ubuntu repository as described above this command will install the version of R corresponding to your current system version. Since this version of R may be a year or two old it is strongly recommended that you add the CRAN repositories so you can run the most up to date version of R.

**Additional Prerequisites for Debian 7**

If you are running Debian 7 (as opposed to an earlier version of Debian or Ubuntu) then you'll also need to install OpenSSL version 0.9.8 prior to installing RStudio Server. See these instructions for more details: [https://support.rstudio.com/hc/en-us/articles/202094776-Installing-OpenSSL-0-9-8-on-Debian-7-Wheezy](https://support.rstudio.com/hc/en-us/articles/202094776-Installing-OpenSSL-0-9-8-on-Debian-7-Wheezy)

**Installation Commands**

After downloading the appropriate Debian/Ubuntu package for RStudio Server Professional you should execute the following commands to complete the installation:

```bash
$ sudo apt-get install gdebi-core
$ sudo apt-get install libapparmor1  # Required only for Ubuntu
$ sudo gdebi <rstudio-server-package.deb>
```

### RedHat/CentOS (5.4+)

**Prerequisites**

RStudio Server has several dependencies on packages (including R itself) found in the Extra Packages for Enterprise Linux (EPEL) repository. If you don't already have this repository available you should add it to your system using the instructions found here: [https://fedoraproject.org/wiki/EPEL](https://fedoraproject.org/wiki/EPEL)
  
After enabling EPEL you should then ensure that you have installed the version of R available from EPEL. You can do this using the following command:

```bash
$ sudo yum install R  
```

**Installation Commands**

After downloading the appropriate RedHat/CentOS package for RStudio Server Professional you should execute the following command to complete the installation:

```bash
sudo yum install openssl098e # Required only for RedHat/CentOS 6 and 7
sudo yum install --nogpgcheck <rstudio-server-package.rpm>
```

Note that the installation of the `openssl098e` package is required only for RedHat/CentOS 6 and 7 (the libraries provided by that package are already included in RedHat/CentOS 5). 

### SUSE Linux Enterprise Server 11 (SP1 and SP2)

The RStudio Server Professional RPM binaries for RedHat/CentOS are also compatible with SLES 11 SP1 and SP2. This section describes the process for installing the RPMs on SUSE Linux Enterprise Server.

**Installing R**

You can install R for SUSE Linux Enterprise Server using the instructions on the CRAN SUSE download page: [http://cran.rstudio.com/bin/linux/suse/](http://cran.rstudio.com/bin/linux/suse/).

Note that the binaries linked to from this page have one additional requirement that isn't satisfied using the default repositories. Before installing R you should install the `libgfortran43` package. This package is available from the [SUSE Linux Enterprise SDK](https://www.suse.com/partners/isv/suse_linux_sdk_9.html). If the SDK repository is available in your environment you can install `libgfortran43` as follows:

```bash
$ sudo zypper install libgfortran43
```

**Additional Prerequisites for SLES**

The RStudio Server Professional RPM binaries link to version 0.9.8 of the **openssl** and **libcrypo** shared libraries. On RedHat systems the shared library files have a suffix of ".6" (e.g. libcrypo.so.6) whereas on SLES they have a suffix of "0.9.8". As a result you should soft-link the existing 0.9.8 shared libraries to a version with a .6 suffix. For example, on a 64-bit system you would do this:

```bash
$ sudo ln -f -s /usr/lib64/libssl.so.0.9.8 /usr/lib64/libssl.so.6
$ sudo ln -f -s /usr/lib64/libcrypto.so.0.9.8 /usr/lib64/libcrypto.so.6
```

The RStudio Server Professional metrics and monitoring features use a set of Python scripts to introspect the system for performance information. As part of installation a Python native extension needs to be built, and this requires the `python-devel-26` package available from the [SUSE Linux Enterprise SDK](https://www.suse.com/partners/isv/suse_linux_sdk_9.html). If the SDK repository is available in your environment you can install `python-devel-26` as follows:

```bash
$ sudo zypper install python-devel-26
```

**Installation Commands**

After downloading the appropriate RPM package for RStudio Server Professional you should execute the following command to complete the installation:

```bash
$ sudo zypper install <rstudio-server-package.rpm>
```

During the installation `zypper` will prompt to ensure that you still want to install even without the `libcrypto.so.6` and `libopenssl.so.6` dependencies satisfied. However, the soft links created as part of preparation for installation (see section above) will satisfy these dependencies so it's safe to continue installation. The prompt will look like this:

```bash
Problem: nothing provides libcrypto.so.6()(64bit) needed by rstudio-server
 Solution 1: do not install rstudio-server
 Solution 2: break rstudio-server by ignoring some of its dependencies

Choose from above solutions by number or cancel [1/2/c] (c): 2
```

You should enter "2" (ignore the dependencies) at this prompt.








