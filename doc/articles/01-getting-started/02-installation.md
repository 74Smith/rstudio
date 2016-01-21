## Installation

### RedHat / CentOS (5+)

**Installing R**

You can install R for RedHat and CentOS using the instructions on CRAN: [https://cran.rstudio.com/bin/linux/redhat/README](https://cran.rstudio.com/bin/linux/redhat/README).

**Installation Commands**

After downloading the appropriate RedHat/CentOS package for RStudio Server Professional you should execute the following command to complete the installation:

```bash
sudo yum install --nogpgcheck <rstudio-server-package.rpm>
```

NOTE: If you are running on RedHat 5 you will need to enable the [EPEL repository](https://fedoraproject.org/wiki/EPEL) to satisfy RStudio's dependencies on the `libffi` and `rrdtool` packages (these packages are part of the base repository in RedHat 6 and 7 so EPEL is not required on those systems).



### Debian (8+) / Ubuntu (12.04+)

**Installing R**

RStudio requires a previous installation of R version 2.11.1 or higher. To install the latest version of R you should first add the CRAN repository to your system as described here:

- Debian: [https://cran.rstudio.com/bin/linux/debian/README.html](https://cran.rstudio.com/bin/linux/debian/README.html)
- Ubuntu: [https://cran.rstudio.com/bin/linux/ubuntu/README.html](https://cran.rstudio.com/bin/linux/ubuntu/README.html)

You can then install R using the following command:
  
```bash
$ sudo apt-get install r-base
```

NOTE: If you do not add the CRAN Debian or Ubuntu repository as described above this command will install the version of R corresponding to your current system version. Since this version of R may be a year or two old it is strongly recommended that you add the CRAN repositories so you can run the most up to date version of R.

**Installation Commands**

After downloading the appropriate Debian/Ubuntu package for RStudio Server Professional you should execute the following commands to complete the installation:

```bash
$ sudo apt-get install gdebi-core
$ sudo gdebi <rstudio-server-package.deb>
```


### openSUSE / SLES (11+)

**Installing R**

You can install R for openSUSE or SLES using the instructions on CRAN: [https://cran.rstudio.com/bin/linux/suse/](https://cran.rstudio.com/bin/linux/suse/).

Note that the binaries linked to from this page have one additional requirement that isn't satisfied using the default repositories. Before installing R you should install the `libgfortran43` package. This package is available from the [SUSE Linux Enterprise SDK](https://www.suse.com/partners/isv/suse_linux_sdk_9.html). If the SDK repository is available in your environment you can install `libgfortran43` as follows:

```bash
$ sudo zypper install libgfortran43
```

**Installation Commands**

After downloading the appropriate RPM package for RStudio Server Professional you should execute the following command to complete the installation:

```bash
$ sudo zypper install <rstudio-server-package.rpm>
```








