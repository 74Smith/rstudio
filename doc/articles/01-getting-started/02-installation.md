## Installation

### Debian (8+) / Ubuntu (12.04+)

**Installing R**

RStudio requires a previous installation of R version 2.11.1 or higher. To install the latest version of R you should first add the CRAN repository to your system as described here:

- Debian: [http://cran.rstudio.com/bin/linux/debian/README.html](http://cran.rstudio.com/bin/linux/debian/README.html)
- Ubuntu: [http://cran.rstudio.com/bin/linux/ubuntu/README.html](http://cran.rstudio.com/bin/linux/ubuntu/README.html)

You can then install R using the following command:
  
```bash
$ sudo apt-get install r-base
```

NOTE: if you do not add the CRAN Debian or Ubuntu repository as described above this command will install the version of R corresponding to your current system version. Since this version of R may be a year or two old it is strongly recommended that you add the CRAN repositories so you can run the most up to date version of R.

**Installation Commands**

After downloading the appropriate Debian/Ubuntu package for RStudio Server Professional you should execute the following commands to complete the installation:

```bash
$ sudo apt-get install gdebi-core
$ sudo apt-get install libapparmor1  # Required only for Ubuntu
$ sudo gdebi <rstudio-server-package.deb>
```

### RedHat / CentOS (5+)

**Prerequisites**

RStudio Server has some dependencies on packages (including R itself) found in the Extra Packages for Enterprise Linux (EPEL) repository. If you don't already have this repository available you should add it to your system using the instructions found here: [https://fedoraproject.org/wiki/EPEL](https://fedoraproject.org/wiki/EPEL)
  
After enabling EPEL you should then ensure that you have installed the version of R available from EPEL. You can do this using the following command:

```bash
$ sudo yum install R  
```

**Installation Commands**

After downloading the appropriate RedHat/CentOS package for RStudio Server Professional you should execute the following command to complete the installation:

```bash
sudo yum install --nogpgcheck <rstudio-server-package.rpm>
```

### openSUSE / SLES (11+)

**Installing R**

You can install R for openSUSE or SLES using the instructions on the CRAN SUSE download page: [http://cran.rstudio.com/bin/linux/suse/](http://cran.rstudio.com/bin/linux/suse/).

Note that the binaries linked to from this page have one additional requirement that isn't satisfied using the default repositories. Before installing R you should install the `libgfortran43` package. This package is available from the [SUSE Linux Enterprise SDK](https://www.suse.com/partners/isv/suse_linux_sdk_9.html). If the SDK repository is available in your environment you can install `libgfortran43` as follows:

```bash
$ sudo zypper install libgfortran43
```

**Installation Commands**

After downloading the appropriate RPM package for RStudio Server Professional you should execute the following command to complete the installation:

```bash
$ sudo zypper install <rstudio-server-package.rpm>
```








