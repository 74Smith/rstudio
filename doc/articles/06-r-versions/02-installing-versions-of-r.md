## Installing Multiple Versions of R

### Binary and Source Versions

Versions of R can be obtained by various means, the most common of which is installing a binary version from a standard apt-get (Debian/Ubuntu) or yum (RHEL) repository. Versions installed this way are nearly always located in the `/usr/lib/R` directory.

You may also have obtained a binary version of R from a vendor like Oracle, Revolution Analytics, or TIBCO. In those cases please consult the vendor's documentation to determine the location where R is installed and update the `/etc/rstudio/r-versions` file to point to it as described in [Determining Available Versions].

To install additional versions of open-source R side-by-side with a version obtained from an apt-get or yum repository you will typically need to build R from source. The next section provides further details and recommendations on building from source.

### Building Additional Versions from Source

#### Installing Dependencies

Installing additional versions of R side-by-side with the system version requires building R from source but is very straightforward. First, ensure that you have the build dependencies required for R. On RedHat/CentOS you'd use this command:

```bash
$ sudo yum-builddep R
```

On Debian/Ubuntu systems you'd use this command:

```bash
$ sudo apt-get build-dep r-base
```

#### Configuring and Building R

Once you've satisfied the build dependencies, you should obtain and unarchive the source tarball for the version of R you want to install. Then from within the extracted source directory execute these commands (this example assumes you are installing R 3.2.0):

```bash
$ ./configure --prefix=/opt/R/3.2.0 --enable-R-shlib
$ make
$ sudo make install
```

Note that the `--enable-R-shlib` option is required in order to make the underlying R shared library available to RStudio Server.

#### Using the System BLAS Libraries

You may also wish to link to the system BLAS libraries rather than use the R internal versions. For this you'd use the following configure command:

```bash
./configure --prefix=/opt/R/3.1.0 --enable-R-shlib --with-blas --with-lapack
```

### Recommended Installation Directories

RStudio Server automatically scans for versions of R at the following locations:

```bash
/usr/lib/R
/usr/lib64/R
/usr/local/lib/R
/usr/local/lib64/R
/opt/local/lib/R
/opt/local/lib64/R
```

In addition, RStudio Server scans all subdirectorires of the following directories within `/opt`:

```bash
/opt/R
/opt/local/R
```

For example, any of the following installed versions of R will be automatically detected by RStudio Server:

```bash
/opt/R/3.1.0
/opt/R/3.2.0
/opt/local/R/3.1.0
/opt/local/R/3.2.0
```

If you have versions of R located at other places in the file system RStudio Server can still utilize them however you'll need to explicitly specify their location in a configuration file (this is covered in more detail in the [Using Multiple Versions] section).





