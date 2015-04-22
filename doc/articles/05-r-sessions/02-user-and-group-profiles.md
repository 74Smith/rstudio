\newpage

## User and Group Profiles

User and Group Profiles enable you to tailor the behavior of R sessions on a per-user or per-group basis. The following attributes of a session can be configured within a profile:

1) Version of R used
2) CPU affinity (i.e. which set of cores the session should be bound to)
3) Scheduling priority (i.e. nice value)
4) Resource limits (maximum memory, processes, open files, etc.)

### Creating Profiles

Profiles are defined within the file `/etc/rstudio/profiles`. Note that this file is not created by default so you'll need to create it if doesn't already exist. Profiles are divided into sections of three different type:

1) Global (`[*]`)

2) Per-group (`[@groupname]`)

3) Per-user (`[username]`)

Here's an example profiles file that illustrates each of these types:

*/etc/rstudio/profiles*

```ini
[*]
cpu-affinity = 1-4
max-processes = 100
max-memory-mb = 2048

[@powerusers]
cpu-affinity = 5-16
nice = -10
max-memory-mb = 4096

[jsmith]
r-version = /opt/R/3.1.0/bin/R
```

This configuration specifies that by default users will run on cores 1 to 4 with a limit of 100 processes and 2GB of virtual memory. It also specifies that members of the `powerusers` group will run on cores 5 to 16 with an elevated nice priority and a limit of 4GB of memory. Finally, the user `jsmith` is configured to use a different version of R from the system default. 

Note that the `/etc/rstudio/profiles` file is processed from top to bottom (i.e. settings matching the current user that occur later in the file always override ones that appeared prior). The settings available within `/etc/rstudio/profiles` are described in more depth below.


### CPU Affinity and Scheduling Priority

If you have users or groups that consistently require more compute resources than others you can use profile settings to reserve CPUs (`cpu-affinity`) as well as raise overall scheduling priority (`nice`).

#### CPU Affinity

The `cpu-affinity` setting specifies which cores on a multi-core system should be used to schedule work for a session. This is specified as a comma-separated list of core numbers (1-based) where both individual cores and ranges of cores can be specified. For example:

```ini
cpu-affinity = 1,2,3,4
cpu-affinity = 1-4
cpu-affinity = 1,2,15-16
```

To determine the number of addressable cores on your system you can use the `nproc` command:

```bash
$ nproc
```

#### Scheduling Priority

The `nice` setting specifies a relative priority for scheduling session CPU time. Negative 20 is the highest nice priority and positive 20 is the lowest priority. The system default niceness for processes is typically 0. The following are all valid nice values:

```ini
nice = -10
nice = 0
nice = 15
```

Scheduler behavior around nice priorities varies by system. For more details see [nice use and effect](http://en.wikipedia.org/wiki/Nice_(Unix)#Use_and_effect).

### Resource Limits

Profiles can also be used to specify limits on available memory as well as the maximum number of processes and open files.

#### Available Memory

The `max-memory-mb` setting controls the maximum amount of addressable memory for R sessions (by default memory is unlimited). This example specifies a limit of 2GB:

```ini
max-memory-mb = 2048
```

Note that this value sets the amount of virtual memory that can be used by a process. Virtual memory includes code (i.e. shared libraries) loaded by the process as well as things like memory mapped files, so can often consume several hundred megabytes even for a vanilla R session. Therefore, you want to be sure not to set this threshold too low (in no case should you set it below 1024).

#### Number of Processes

The `max-processes` settings controls the maximum number of processes createable by a user. This setting is useful to prevent either inadvertent or malicious [fork bombs](http://en.wikipedia.org/wiki/Fork_bomb). The following example sets a limit of 200 processes:

```ini
max-processes = 200
```

#### Number of Open Files

In most Linux environments there is a maximum of 1024 open files per process. This is typically more than enough, but if you have a particular applications that requires more open files the `max-open-files` setting can be used to increase the limit. For example:

```ini
max-open-files = 2048
```

### Using Multiple Versions of R

As illustrated above, you can bind users or groups to distinct versions of R installed on your server. This is controlled by the `r-version` option. Here are several examples of it's use:

```ini
r-version = /usr/bin/R
r-version = /usr/lib/R/bin/R
r-version = /usr/local/R/bin/R
r-version = /opt/R/3.1.0/bin/R
```

Note that `r-version` specifies the full path to the binary used to invoke R within the shell (rather than the directory where R is installed). The first two lines in the above example are equivalent (since `/usr/bin/R` is typically either an alias to or copy of `/usr/lib/R/bin/R`).

#### Installing Additional Versions of R

Installing additional versions of R side-by-side with the system version requires building R from source but is very straightforward. First, ensure that you have the build dependencies required for R. On RedHat/CentOS you'd use this command:

```bash
$ sudo yum-builddep R
```

On Debian/Ubuntu systems you'd use this command:

```bash
$ sudo apt-get build-dep r-base
```

Once you've satisfied the build dependencies, you should obtain and unarchive the source tarball for the version of R you want to install. Then from within the extracted source directory execute these commands (this example assumes you are installing R 3.1.0):

```bash
$ ./configure --prefix=/opt/R/3.1.0 --enable-R-shlib
$ make
$ sudo make install
```

Note that the `--enable-R-shlib` option is required in order to make the underlying R runtime library available to RStudio Server.

You may also wish to link to the system BLAS libraries rather than use the R internal versions. For this you'd use the following configure command:

```bash
./configure --prefix=/opt/R/3.1.0 --enable-R-shlib --with-blas --with-lapack
```

This version of R could then be specified with a profile setting as follows:

```ini
r-version = /opt/R/3.1.0/bin/R
```

Note that the full path to the R executable rather than the R home directory is specified.





